(function (root) {
  "use strict";
  const checkout = JSON.stringify(
    {
      user: {
        id: "7849fbc5-87fd-446d-8d9c-de25298f1092",
        validatedEmail: "test@stash.gg",
        displayName: "Test User",
      },
      item: {
        id: "realMoneyProduct_gems_001",
        name: "Handful of Blackstone",
        pricePerItem: "1.99",
        quantity: 1,
        imageUrl: "https://static.stash.gg/stash_logo_128.png",
      },
      currency: "USD",
      createPaymentIntent: true,
      regionCode: "US",
    },
    null,
    2,
  );
  const webshop = JSON.stringify(
    {
      user: {
        id: "7849fbc5-87fd-446d-8d9c-de25298f1092",
        validatedEmail: "test@stash.gg",
        displayName: "Test User",
      },
      target: "STORE",
    },
    null,
    2,
  );
  const products = [
    {
      id: "adventurer_pouch",
      name: "Adventurer's Pouch",
      price: "4.99",
      icon: "gem",
      color: "purple",
      grants: ["500 Gems", "3 Boosters"],
      gems: 500,
      boosters: 3,
    },
    {
      id: "shadow_chest",
      name: "Shadow Chest",
      price: "19.99",
      icon: "chestRuby",
      color: "yellow",
      grants: ["2,500 Gems", "Epic Skin"],
      gems: 2500,
    },
    {
      id: "warrior_pass",
      name: "Warrior's Pass",
      price: "9.99",
      icon: "adventure",
      color: "green",
      grants: ["Season XII Access"],
      gems: 0,
    },
    {
      id: "dragons_hoard",
      name: "Dragon's Hoard",
      price: "49.99",
      icon: "store",
      color: "red",
      grants: ["10,000 Gems", "Legendary Set"],
      gems: 10000,
    },
  ];
  function instance(fields) {
    return {
      id:
        typeof crypto.randomUUID === "function"
          ? crypto.randomUUID()
          : Array.from(crypto.getRandomValues(new Uint8Array(16)), (x) =>
              x.toString(16).padStart(2, "0"),
            ).join(""),
      name: "Untitled",
      appId: "",
      ingressSecret: "",
      production: false,
      checkoutPayload: checkout,
      webshopPayload: webshop,
      ...fields,
    };
  }
  function parseInstances(text, existing) {
    if (text.length > 1024 * 1024)
      throw Error("Instance document exceeds 1 MB.");
    const document = JSON.parse(text);
    if (!document || !Array.isArray(document.instances))
      throw Error("Expected an instances array.");
    const added = [];
    for (const entry of document.instances) {
      if (
        !entry ||
        typeof entry.appId !== "string" ||
        typeof entry.ingressSecret !== "string"
      )
        throw Error("Every instance needs an App ID and ingress secret.");
      const appId = entry.appId.trim(),
        ingressSecret = entry.ingressSecret.trim();
      if (
        !appId ||
        !ingressSecret ||
        [...existing, ...added].some(
          (i) => i.appId === appId && i.ingressSecret === ingressSecret,
        )
      )
        continue;
      const textField = (key, fallback) =>
        typeof entry[key] === "string" && entry[key].trim()
          ? entry[key]
          : fallback;
      added.push(
        instance({
          name: textField("name", "Untitled").trim(),
          appId,
          ingressSecret,
          production: entry.production === true,
          checkoutPayload: textField("checkoutPayload", checkout),
          webshopPayload: textField("webshopPayload", webshop),
        }),
      );
    }
    return added;
  }
  function exportInstances(instances) {
    return JSON.stringify(
      {
        version: 2,
        instances: instances.map(
          ({
            name,
            appId,
            ingressSecret,
            production,
            checkoutPayload,
            webshopPayload,
          }) => ({
            name,
            appId,
            ingressSecret,
            production,
            checkoutPayload,
            webshopPayload,
          }),
        ),
      },
      null,
      2,
    );
  }
  function payloadFor(product) {
    return JSON.stringify({
      item: {
        id: product.id,
        name: product.name,
        pricePerItem: product.price,
        quantity: 1,
      },
      user: { id: "sample_user_001" },
      currency: "USD",
      regionCode: "US",
    });
  }
  function configuration(input = {}) {
    const dimension = (key, fallback, minimum) =>
      Number.isFinite(input[key]) && input[key] >= minimum
        ? input[key]
        : fallback;
    return {
      preferredContentWidth: dimension("preferredContentWidth", 400, 1),
      preferredContentHeight: dimension("preferredContentHeight", 560, 1),
      maximumContentHeight: dimension("maximumContentHeight", 720, 0),
      edgeMargin: dimension("edgeMargin", 16, 0),
      allowDismiss: input.allowDismiss !== false,
      autoClose: input.autoClose !== false,
      presentation: input.presentation === "window" ? "window" : "attached",
    };
  }
  const maximumHeightPosition = (height) =>
    height <= 0 ? 0 : Math.max(1, height - 239);
  const maximumHeight = (position) => (position <= 0 ? 0 : position + 239);
  function grant(inventory, product) {
    const result = {
      ...inventory,
      gems: inventory.gems + product.gems,
      boosters: inventory.boosters + (product.boosters || 0),
    };
    if (product.id === "shadow_chest") result.epicSkin = true;
    if (product.id === "warrior_pass") result.battlePass = true;
    if (product.id === "dragons_hoard")
      result.legendarySets = (inventory.legendarySets || 0) + 1;
    return result;
  }
  const api = {
    checkout,
    webshop,
    products,
    instance,
    parseInstances,
    exportInstances,
    payloadFor,
    configuration,
    maximumHeightPosition,
    maximumHeight,
    grant,
  };
  if (typeof module !== "undefined") module.exports = api;
  root.SampleModel = api;
})(typeof window === "undefined" ? globalThis : window);
