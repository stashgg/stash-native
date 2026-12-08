"use strict";
const M = window.SampleModel;
const paths = {
  card: '<rect x="3" y="5" width="18" height="14" rx="3"/><path d="M3 10h18M7 15h4"/>',
  sliders:
    '<path d="M4 7h6m4 0h6M4 17h10m4 0h2"/><circle cx="12" cy="7" r="2"/><circle cx="16" cy="17" r="2"/>',
  shop: '<path d="M4 9h16l-1 11H5L4 9Zm4 0V6a4 4 0 0 1 8 0v3"/>',
  key: '<circle cx="8" cy="8" r="4"/><path d="m11 11 9 9m-4-4 3-3m-6 0 3-3"/>',
  browser:
    '<rect x="3" y="3" width="18" height="18" rx="4"/><path d="M3 8h18M7 5.5h.1m3 0h.1"/>',
  chevron: '<path d="m9 5 7 7-7 7"/>',
  code: '<path d="m8 6-6 6 6 6m8-12 6 6-6 6m-3-15-2 18"/>',
  check: '<path d="m5 12 4 4L19 6"/>',
  plus: '<path d="M12 5v14M5 12h14"/>',
};
const icon = (name) =>
  `<svg viewBox="0 0 24 24" aria-hidden="true">${paths[name] || paths.card}</svg>`;
const escape = (text) =>
  String(text ?? "").replace(
    /[&<>"']/g,
    (c) =>
      ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[
        c
      ],
  );
const $ = (id) => document.getElementById(id);
let state = {
  instances: [],
  selectedId: "",
  config: M.configuration(),
  inspectable: false,
  inventory: { gems: 0, boosters: 0 },
};
let boot = {},
  tab = "test",
  events = [],
  sequence = 0,
  pending = null,
  pendingProduct = null,
  canSave = false;
const urls = { card: "", browser: "" };
function send(action, fields = {}) {
  const message = { action, ...fields };
  if (window.webkit?.messageHandlers?.stashSample)
    window.webkit.messageHandlers.stashSample.postMessage(message);
  else if (window.chrome?.webview) window.chrome.webview.postMessage(message);
}
function active() {
  return (
    state.instances.find((i) => i.id === state.selectedId) || state.instances[0]
  );
}
function save() {
  if (canSave) send("save", { state: JSON.stringify(state) });
}
function status(text) {
  $("status").textContent = text;
}
function chip(text, kind = "") {
  const item = document.createElement("div");
  item.className = "chip " + kind;
  item.textContent = text;
  $("chips").append(item);
  while ($("chips").children.length > 3) $("chips").firstChild.remove();
  setTimeout(() => item.remove(), 5000);
}
function modal(title, content, configure) {
  $("modal-title").textContent = title;
  $("modal-content").innerHTML = content;
  if (!$("modal").open) {
    if (typeof $("modal").showModal === "function") $("modal").showModal();
    else $("modal").setAttribute("open", "");
  }
  configure?.();
}
function closeModal() {
  if (typeof $("modal").close === "function") $("modal").close();
  else $("modal").removeAttribute("open");
}
function row(name, detail, nameIcon, actions, extra = "") {
  return `<div class="row"><div class="row-icon ${extra}">${icon(nameIcon)}</div><div class="row-body"><div class="row-title">${name}</div><div class="row-description">${detail}</div></div><div class="row-actions">${actions}</div></div>`;
}
function button(text, action, style = "secondary", data = "") {
  return `<button class="${style}" data-action="${action}" ${data}>${text}</button>`;
}
function section(title, content) {
  return `<div class="section-heading">${title}</div><section class="panel">${content}</section>`;
}
function currentInstanceLabel() {
  $("active-instance").querySelector("span:nth-child(2)").textContent =
    active()?.name || "Choose instance";
}
function renderTest() {
  const request = (mode) =>
    `${button("Payload", "payload", "text-button", `data-kind="${mode}"`)}${button("Generate & Open", "generate", "primary", `data-mode="${mode}"`)}`;
  $("content").innerHTML =
    section(
      "Checkout card",
      row(
        "Stash Pay checkout",
        "Open checkout in a native card over this window.",
        "card",
        request("card"),
      ) +
        `<div class="url-row"><input id="card-url" type="url" aria-label="Checkout card URL" placeholder="Or paste a checkout URL" value="${escape(urls.card)}">${button("Open", "open", "secondary", 'data-mode="card"')}</div>`,
    ) +
    section(
      "Browser",
      row(
        "Checkout in browser",
        "Hand checkout off to your default browser.",
        "browser",
        request("browser"),
        "green",
      ) +
        `<div class="url-row"><input id="browser-url" type="url" aria-label="Browser checkout URL" placeholder="Or paste a checkout URL" value="${escape(urls.browser)}">${button("Open", "open", "secondary", 'data-mode="browser"')}</div>` +
        row(
          "Stash webshop",
          "Generate a webshop link for the selected instance.",
          "shop",
          `${button("Payload", "payload", "text-button", 'data-kind="webshop"')}${button("Open Webshop", "generate", "secondary", 'data-mode="webshop"')}`,
          "green",
        ),
    ) +
    section(
      "Test tools",
      row(
        "Hosted test page",
        "Try expand, collapse, lock and payment callbacks.",
        "code",
        button("Open", "hosted"),
      ) +
        row(
          "Validation matrix",
          "Run the local bridge and navigation checks.",
          "check",
          button("Run", "matrix"),
        ) +
        row(
          "Presentation",
          "Close the card, or clear a stale presentation state.",
          "card",
          button("Dismiss", "dismiss") + button("Reset", "reset"),
        ),
    ) +
    `<p class="note">Desktop opens external links in the system browser. Browser-close callbacks, portrait orientation and QR scanning are available on mobile.</p>`;
}
function renderSettings() {
  const c = state.config;
  const slider = (key, name, min, max, value) =>
    `<div class="row"><label class="setting" for="${key}"><span class="setting-title"><span>${name}</span><output id="${key}-value">${key === "maximumContentHeight" ? (value === 0 ? "Available" : M.maximumHeight(value) + " pt") : value + (key === "edgeMargin" ? "" : " pt")}</output></span><input id="${key}" data-setting="${key}" type="range" min="${min}" max="${max}" value="${value}"></label></div>`;
  const toggle = (key, name, description, checked) =>
    `<div class="row switch-row"><label><span><span class="row-title">${name}</span><span class="row-description block">${description}</span></span><input type="checkbox" data-setting="${key}" ${checked ? "checked" : ""}></label></div>`;
  $("content").innerHTML =
    section(
      "Card dimensions",
      slider(
        "preferredContentWidth",
        "Preferred width",
        240,
        1200,
        c.preferredContentWidth,
      ) +
        slider(
          "preferredContentHeight",
          "Resting height",
          240,
          1200,
          c.preferredContentHeight,
        ) +
        slider(
          "maximumContentHeight",
          "Maximum height",
          0,
          961,
          M.maximumHeightPosition(c.maximumContentHeight),
        ) +
        slider("edgeMargin", "Edge margin", 0, 64, c.edgeMargin),
    ) +
    `<p class="note">Sizes are ${boot.platform === "macos" ? "points" : "DIPs"}. Available window space takes precedence. Maximum height 0 expands to all available space.</p>` +
    section(
      "Presentation options",
      toggle(
        "autoClose",
        "Close after payment",
        "Close the card after success or failure.",
        c.autoClose,
      ) +
        toggle(
          "allowDismiss",
          "Allow dismissal",
          "Let the player dismiss with Esc or a click outside.",
          c.allowDismiss,
        ) +
        toggle(
          "window",
          "Standalone window",
          "Show checkout in its own window.",
          c.presentation === "window",
        ),
    ) +
    section(
      "Developer options",
      toggle(
        "inspectable",
        "Inspectable webviews",
        "Enable Safari Web Inspector or Edge DevTools.",
        state.inspectable,
      ) +
        row(
          "SDK version",
          escape(boot.version),
          "code",
          button("Reset defaults", "defaults"),
        ),
    ) +
    `<p class="note">Checkout link generation runs in this sample for testing. Generate and sign links on your backend in a production game.</p>`;
}
function renderShop() {
  const count = (n) =>
    new Intl.NumberFormat("en", {
      notation: n >= 10000 ? "compact" : "standard",
      maximumFractionDigits: 1,
    }).format(n);
  $("content").innerHTML =
    `<section class="shop"><div class="shop-top"><strong>Adventure Store</strong><div class="inventory"><img src="assets/gem_icon_128px.png" alt="Gems"><span>${count(state.inventory.gems)}</span><img src="assets/coin_icon_128px.png" alt="Boosters"><span>${count(state.inventory.boosters)}</span></div></div><div class="shop-grid">${M.products.map((p) => `<article class="product ${p.color}"><div class="slot"><img src="assets/${p.icon}_icon_128px.png" alt=""></div><h3>${escape(p.name)}</h3><small>${escape(p.grants.join(" · "))}</small><button class="buy" data-action="buy" data-product="${p.id}" aria-label="Buy ${escape(p.name)} for $${p.price}">$${p.price}</button></article>`).join("")}</div></section><p class="note">A sample game store using the same products and artwork as mobile. Inventory is a local demonstration; production games verify and grant purchases on the backend.</p>`;
}
function renderInstances() {
  $("content").innerHTML =
    `<div class="toolbar">${button("Add instance", "add-instance", "primary")}${button("Import", "import")}${button("Export", "export")}</div><section class="panel">${state.instances.map((i) => row(escape(i.name), `${escape(i.appId)} · ${i.production ? "Production" : "Test"}`, "key", `${button(i.id === state.selectedId ? "Selected" : "Select", "select-instance", i.id === state.selectedId ? "text-button" : "secondary", `data-id="${escape(i.id)}"`)}${button("Edit", "edit-instance", "secondary", `data-id="${escape(i.id)}"`)}`)).join("")}</section><p class="note">Instances and their payloads are stored with ${boot.platform === "macos" ? "macOS Keychain" : "Windows data protection"}. Generated links stay in memory. Exported JSON includes ingress secrets; share it only with trusted testers.</p>`;
}
function render() {
  const titles = {
    test: ["Test", "Try checkout in your game window."],
    settings: ["Settings", "Configure the native checkout card."],
    shop: ["Sample Shop", "A game store, powered by Stash Pay."],
    instances: ["Instances", "Manage credentials and request payloads."],
  };
  [$("page-title").textContent, $("page-subtitle").textContent] = titles[tab];
  document
    .querySelectorAll("[data-tab]")
    .forEach((b) =>
      b.setAttribute("aria-current", b.dataset.tab === tab ? "page" : "false"),
    );
  currentInstanceLabel();
  ({
    test: renderTest,
    settings: renderSettings,
    shop: renderShop,
    instances: renderInstances,
  })[tab]();
  document
    .querySelectorAll('[data-action="generate"],[data-action="buy"]')
    .forEach((b) => (b.disabled = !!pending));
}
function changeTab(next) {
  if (pending) {
    pending = null;
    sequence++;
    send("cancel");
    status("Request cancelled");
  }
  tab = next;
  render();
  document.querySelector(".workspace").scrollIntoView();
}
function editPayload(kind) {
  const entry = active(),
    key = kind === "webshop" ? "webshopPayload" : "checkoutPayload";
  modal(
    kind === "webshop" ? "Webshop payload" : "Checkout payload",
    `<p class="note">The exact JSON text is signed and sent to the server.</p><textarea id="payload-text" class="payload" aria-label="Request payload">${escape(entry[key])}</textarea><div class="modal-actions">${button("Restore default", "restore-payload", "secondary", `data-kind="${kind}"`)}${button("Save payload", "save-payload", "primary", `data-key="${key}"`)}</div>`,
  );
}
function editInstance(id) {
  const entry = id ? state.instances.find((i) => i.id === id) : M.instance();
  modal(
    id ? "Edit instance" : "Add instance",
    `<label class="field">Name<input id="instance-name" value="${escape(entry.name)}" autocomplete="off"></label><label class="field">App ID<input id="instance-app" value="${escape(entry.appId)}" autocomplete="off" spellcheck="false"></label><label class="field">Ingress secret<input id="instance-secret" type="password" value="${escape(entry.ingressSecret)}" autocomplete="new-password" spellcheck="false"></label><label class="field">Environment<select id="instance-environment"><option value="test">Test</option><option value="production" ${entry.production ? "selected" : ""}>Production</option></select></label><p class="note">Use test-instance credentials. Production request signing belongs on your backend.</p><div class="modal-actions">${id && state.instances.length > 1 ? button("Delete", "delete-instance", "danger", `data-id="${id}"`) : ""}${button("Save instance", "save-instance", "primary", `data-id="${entry.id}"`)}</div>`,
  );
}
function request(mode, productId) {
  const entry = active();
  if (!entry?.appId.trim() || !entry?.ingressSecret.trim()) {
    chip("Add an App ID and ingress secret in Instances.", "error");
    return;
  }
  const product = M.products.find((p) => p.id === productId);
  const payload = product
    ? M.payloadFor(product)
    : mode === "webshop"
      ? entry.webshopPayload
      : entry.checkoutPayload;
  try {
    const json = JSON.parse(payload);
    if (!json || Array.isArray(json) || typeof json !== "object") throw Error();
  } catch {
    chip("The request payload must be a JSON object.", "error");
    return;
  }
  pendingProduct = null;
  pending = { id: ++sequence, mode, product };
  render();
  status("Generating checkout link…");
  send("generate", {
    id: pending.id,
    appId: entry.appId.trim(),
    ingressSecret: entry.ingressSecret.trim(),
    production: entry.production,
    payload,
    webshop: mode === "webshop",
  });
}
function open(mode, url, product = null) {
  try {
    if (new URL(url).protocol !== "https:") throw Error();
  } catch {
    chip("Enter a valid HTTPS checkout URL.", "error");
    return;
  }
  pendingProduct = product;
  send("open", { mode, url, config: JSON.stringify(state.config) });
}
function showEvents() {
  modal(
    "Callbacks",
    `<p class="note">Latest ${events.length} events. Signed URLs and payment payloads are redacted.</p><div>${
      events.length
        ? events
            .slice()
            .reverse()
            .map(
              (e) =>
                `<div class="event"><strong>${escape(e.type)}</strong><br><code>${escape(e.summary)}</code><br><small>${escape(e.time)}</small></div>`,
            )
            .join("")
        : '<div class="empty">Callbacks appear here after you open checkout.</div>'
    }</div><div class="modal-actions">${button("Clear callbacks", "clear-events")}</div>`,
  );
}
function handleAction(b) {
  const action = b.dataset.action;
  if (action === "generate") request(b.dataset.mode);
  else if (action === "buy") request("shop", b.dataset.product);
  else if (action === "open") {
    const mode = b.dataset.mode;
    urls[mode] = $(mode + "-url").value;
    open(mode, urls[mode]);
  } else if (action === "payload") editPayload(b.dataset.kind);
  else if (action === "save-payload") {
    try {
      const value = $("payload-text").value;
      const json = JSON.parse(value);
      if (!json || typeof json !== "object" || Array.isArray(json))
        throw Error();
      active()[b.dataset.key] = value;
      save();
      closeModal();
      chip("Payload saved", "success");
    } catch {
      chip("Enter a valid JSON object.", "error");
    }
  } else if (action === "restore-payload")
    $("payload-text").value =
      b.dataset.kind === "webshop" ? M.webshop : M.checkout;
  else if (["dismiss", "reset", "hosted", "matrix"].includes(action)) {
    pendingProduct = null;
    send(action, { config: JSON.stringify(state.config) });
  } else if (action === "defaults") {
    state.config = M.configuration();
    state.inspectable = false;
    send("inspect", { enabled: false });
    save();
    render();
  } else if (action === "add-instance") editInstance();
  else if (action === "edit-instance") editInstance(b.dataset.id);
  else if (action === "select-instance") {
    state.selectedId = b.dataset.id;
    urls.card = "";
    urls.browser = "";
    save();
    render();
  } else if (action === "save-instance") {
    const fields = {
      name: $("instance-name").value.trim() || "Untitled",
      appId: $("instance-app").value.trim(),
      ingressSecret: $("instance-secret").value.trim(),
      production: $("instance-environment").value === "production",
    };
    if (!fields.appId || !fields.ingressSecret) {
      chip("App ID and ingress secret are required.", "error");
      return;
    }
    const entry = state.instances.find((i) => i.id === b.dataset.id);
    if (entry) Object.assign(entry, fields);
    else state.instances.push(M.instance({ id: b.dataset.id, ...fields }));
    state.selectedId = b.dataset.id;
    urls.card = "";
    urls.browser = "";
    save();
    closeModal();
    render();
  } else if (action === "delete-instance") {
    state.instances = state.instances.filter((i) => i.id !== b.dataset.id);
    if (!active()) state.selectedId = state.instances[0].id;
    if (!state.instances.some((i) => i.id === state.selectedId))
      state.selectedId = state.instances[0].id;
    save();
    closeModal();
    render();
  } else if (action === "import")
    modal(
      "Import instances",
      `<p class="note">Paste an instance export from iOS, Android or desktop. Existing credentials are skipped.</p><textarea id="transfer-text" class="payload" aria-label="Instance JSON" spellcheck="false"></textarea><div class="modal-actions">${button("Import instances", "do-import", "primary")}</div>`,
    );
  else if (action === "do-import") {
    try {
      const added = M.parseInstances($("transfer-text").value, state.instances);
      state.instances.push(...added);
      save();
      closeModal();
      render();
      chip(
        `${added.length} instance${added.length === 1 ? "" : "s"} imported`,
        "success",
      );
    } catch (e) {
      chip(e.message || "Invalid instance document.", "error");
    }
  } else if (action === "export")
    modal(
      "Export instances",
      `<p class="note">This document includes ingress secrets. Share it only with trusted testers.</p><textarea id="transfer-text" class="payload" aria-label="Exported instance JSON" readonly>${escape(M.exportInstances(state.instances))}</textarea><div class="modal-actions">${button("Copy JSON", "copy-export", "primary")}</div>`,
    );
  else if (action === "copy-export") {
    send("copy", { text: $("transfer-text").value });
    chip("Instance JSON copied", "success");
  } else if (action === "clear-events") {
    events = [];
    $("event-count").textContent = "0";
    send("clear");
    showEvents();
  }
}
window.stashSampleReceive = (message) => {
  if (message.type === "boot") {
    boot = message;
    canSave = !message.storageError;
    const bundled = M.instance({
      name: "Howling Woods",
      appId: message.appId,
      ingressSecret: message.ingressSecret,
    });
    try {
      const restored = message.state ? JSON.parse(message.state) : null;
      if (restored) {
        if (
          !Array.isArray(restored.instances) ||
          !restored.instances.length ||
          restored.instances.some(
            (i) =>
              !i ||
              [
                "id",
                "name",
                "appId",
                "ingressSecret",
                "checkoutPayload",
                "webshopPayload",
              ].some((k) => typeof i[k] !== "string"),
          )
        )
          throw Error("Invalid saved instances");
        state.instances = restored.instances;
        state.selectedId = restored.selectedId;
        state.config = M.configuration(restored.config);
        state.inspectable = restored.inspectable === true;
        state.inventory.epicSkin = restored.inventory?.epicSkin === true;
        state.inventory.battlePass = restored.inventory?.battlePass === true;
        for (const key of ["gems", "boosters", "legendarySets"])
          state.inventory[key] =
            Number.isSafeInteger(restored.inventory?.[key]) &&
            restored.inventory[key] >= 0
              ? restored.inventory[key]
              : 0;
      } else {
        state.instances = [bundled];
        state.selectedId = bundled.id;
      }
    } catch {
      canSave = false;
      state.instances = [bundled];
      state.selectedId = bundled.id;
      chip(
        "Saved instances could not be read. Changes stay in this session.",
        "error",
      );
    }
    if (!state.instances.some((i) => i.id === state.selectedId))
      state.selectedId = state.instances[0].id;
    document.querySelector(".platform").textContent =
      boot.platform === "macos" ? "macOS" : "Windows";
    document.querySelector(".sdk-version").textContent = boot.version;
    send("inspect", { enabled: state.inspectable });
    render();
    status("Ready");
    if (message.storageError)
      chip(
        "Secure storage is unavailable. Changes stay in this session.",
        "error",
      );
    send("ui-ready");
  } else if (message.type === "generated") {
    if (!pending || pending.id !== message.id) return;
    const finished = pending;
    pending = null;
    render();
    if (message.error) {
      status(message.error);
      chip(message.error, "error");
      return;
    }
    status("Checkout link generated");
    if (finished.mode !== "shop")
      urls[finished.mode === "card" ? "card" : "browser"] = message.url;
    render();
    open(
      finished.mode === "card" || finished.mode === "shop" ? "card" : "browser",
      message.url,
      finished.product,
    );
  } else if (message.type === "event") {
    events.push({
      ...message,
      type: message.event,
      time: new Date().toLocaleTimeString(),
    });
    events = events.slice(-200);
    $("event-count").textContent = events.length;
    status(message.summary);
    if (
      [
        "paymentSuccess",
        "paymentFailure",
        "cardDismissed",
        "networkError",
        "externalPayment",
      ].includes(message.event)
    ) {
      chip(
        message.summary,
        message.event === "paymentSuccess"
          ? "success"
          : ["paymentFailure", "networkError"].includes(message.event)
            ? "error"
            : "",
      );
    }
    if (message.event === "paymentSuccess" && pendingProduct) {
      const product = pendingProduct;
      pendingProduct = null;
      state.inventory = M.grant(state.inventory, product);
      save();
      if (tab === "shop") render();
      modal(
        "Purchase complete",
        `<div class="reward"><img class="grant-icon" src="assets/tickV1_icon_128px.png" alt=""><h2>${escape(product.name)}</h2><p>${product.grants.map(escape).join("<br>")}</p><p class="note">Added to your sample inventory.</p></div>`,
      );
    } else if (
      ["paymentFailure", "cardDismissed", "networkError"].includes(
        message.event,
      ) ||
      (message.event === "externalPayment" && !message.presented)
    )
      pendingProduct = null;
  } else if (message.type === "storage-error") {
    canSave = false;
    chip("Could not save securely. Changes stay in this session.", "error");
  } else if (message.type === "error") {
    status(message.message);
    chip(message.message, "error");
  }
};
document
  .querySelectorAll("[data-icon]")
  .forEach((e) => (e.innerHTML = icon(e.dataset.icon)));
document.addEventListener("click", (event) => {
  const nav = event.target.closest("[data-tab]");
  if (nav) changeTab(nav.dataset.tab);
  const action = event.target.closest("[data-action]");
  if (action && !action.disabled) handleAction(action);
});
document.addEventListener("input", (event) => {
  const key = event.target.dataset.setting;
  if (event.target.type === "range" && key)
    $(key + "-value").textContent =
      key === "maximumContentHeight" && Number(event.target.value) === 0
        ? "Available"
        : (key === "maximumContentHeight"
            ? M.maximumHeight(Number(event.target.value))
            : event.target.value) + (key === "edgeMargin" ? "" : " pt");
});
document.addEventListener("change", (event) => {
  const key = event.target.dataset.setting;
  if (!key) return;
  if (key === "window")
    state.config.presentation = event.target.checked ? "window" : "attached";
  else if (key === "inspectable") {
    state.inspectable = event.target.checked;
    send("inspect", { enabled: state.inspectable });
  } else
    state.config[key] =
      event.target.type === "checkbox"
        ? event.target.checked
        : key === "maximumContentHeight"
          ? M.maximumHeight(Number(event.target.value))
          : Number(event.target.value);
  save();
});
$("active-instance").addEventListener("click", () => changeTab("instances"));
$("show-events").addEventListener("click", showEvents);
$("modal-close").addEventListener("click", closeModal);
window.stashSampleProof = () => {
  const original =
    typeof structuredClone === "function"
      ? structuredClone(state)
      : JSON.parse(JSON.stringify(state));
  const saving = canSave;
  canSave = false;
  try {
    const check = (condition, name) => {
      if (!condition) throw Error(name);
    };
    check(document.querySelectorAll("[data-tab]").length === 4, "four tabs");
    changeTab("settings");
    check(document.querySelectorAll("[data-setting]").length === 8, "settings");
    const maximum = $("maximumContentHeight");
    maximum.value = "1";
    maximum.dispatchEvent(new Event("change", { bubbles: true }));
    check(
      state.config.maximumContentHeight === 240,
      "available-to-minimum sizing",
    );
    changeTab("instances");
    document.querySelector('[data-action="add-instance"]').click();
    $("instance-name").value = "UI fixture";
    $("instance-app").value = "ui-fixture-app";
    $("instance-secret").value = "Zml4dHVyZQ==";
    document.querySelector('[data-action="save-instance"]').click();
    check(active().appId === "ui-fixture-app", "instance selection");
    editPayload("card");
    const payload = '{ "user": { "id": "ui-fixture" } }';
    $("payload-text").value = payload;
    document.querySelector('[data-action="save-payload"]').click();
    check(active().checkoutPayload === payload, "verbatim payload editing");
    document.querySelector('[data-action="export"]').click();
    const exported = JSON.parse($("transfer-text").value);
    check(
      exported.version === 2 &&
        exported.instances.some((i) => i.checkoutPayload === payload),
      "mobile export",
    );
    closeModal();
    changeTab("shop");
    check(
      document.querySelectorAll('[data-action="buy"]').length === 4,
      "shop products",
    );
    const count = events.length;
    window.stashSampleReceive({
      type: "event",
      event: "pageLoaded",
      summary: "pageLoaded 10",
    });
    check(
      events.length === count + 1 &&
        events[events.length - 1].type === "pageLoaded",
      "callback display",
    );
    pending = { id: 100, mode: "card" };
    window.stashSampleReceive({
      type: "generated",
      id: 99,
      url: "https://example.test/obsolete",
    });
    check(pending?.id === 100, "obsolete request response");
    return true;
  } finally {
    pending = null;
    state = original;
    canSave = saving;
    closeModal();
    changeTab("test");
  }
};
send("ready");
