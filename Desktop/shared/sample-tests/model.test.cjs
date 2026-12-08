const { test } = require("node:test");
const assert = require("node:assert/strict");
const M = require("../sample-ui/model.js");
const existing = () =>
  M.instance({
    name: "Fixture",
    appId: "fixture-app",
    ingressSecret: "Zml4dHVyZQ==",
  });

test("mobile instance exports round-trip credentials and exact per-instance payloads", () => {
  const entry = existing();
  entry.checkoutPayload = '{ "unicode": "Žluťoučký", "line": "a\\nb" }';
  entry.webshopPayload = '{ "target": "STORE" }';
  entry.production = true;
  const document = JSON.parse(M.exportInstances([entry]));
  assert.equal(document.version, 2);
  assert.equal("id" in document.instances[0], false);
  const imported = M.parseInstances(JSON.stringify(document), []);
  assert.equal(imported[0].checkoutPayload, entry.checkoutPayload);
  assert.equal(imported[0].webshopPayload, entry.webshopPayload);
  assert.equal(imported[0].ingressSecret, entry.ingressSecret);
  assert.equal(imported[0].production, true);
  assert.notEqual(imported[0].id, entry.id);
});

test("an invalid entry rejects an entire import before existing instances change", () => {
  const original = [existing()];
  const snapshot = JSON.stringify(original);
  const document = {
    instances: [
      { appId: "new", ingressSecret: "secret" },
      { appId: "broken", ingressSecret: 123 },
    ],
  };
  assert.throws(() => M.parseInstances(JSON.stringify(document), original));
  assert.equal(JSON.stringify(original), snapshot);
});

test("duplicate and blank credentials are skipped and optional types follow mobile rules", () => {
  const entry = existing();
  const imported = M.parseInstances(
    JSON.stringify({
      version: 1,
      instances: [
        entry,
        { appId: " ", ingressSecret: "x" },
        {
          appId: "new",
          ingressSecret: "new-key",
          production: 1,
          name: 7,
          checkoutPayload: [],
        },
        { appId: "new", ingressSecret: "new-key" },
      ],
    }),
    [entry],
  );
  assert.equal(imported.length, 1);
  assert.equal(imported[0].name, "Untitled");
  assert.equal(imported[0].production, false);
  assert.equal(imported[0].checkoutPayload, M.checkout);
});

test("malformed or oversized import documents are rejected", () => {
  for (const text of [
    "null",
    "{}",
    "[]",
    '{"instances":[null]}',
    "{",
    " ".repeat(1024 * 1024 + 1),
  ]) {
    assert.throws(() => M.parseInstances(text, []));
  }
});

test("card settings normalize invalid values without changing supplied configuration", () => {
  const raw = {
    preferredContentWidth: NaN,
    preferredContentHeight: -2,
    maximumContentHeight: 0,
    edgeMargin: Infinity,
    presentation: "bogus",
    autoClose: false,
  };
  assert.deepEqual(M.configuration(raw), {
    preferredContentWidth: 400,
    preferredContentHeight: 560,
    maximumContentHeight: 0,
    edgeMargin: 16,
    presentation: "attached",
    autoClose: false,
    allowDismiss: true,
  });
  assert.ok(Number.isNaN(raw.preferredContentWidth));
  assert.equal(M.maximumHeight(0), 0);
  assert.equal(M.maximumHeight(1), 240);
  assert.equal(M.maximumHeightPosition(720), 481);
  assert.equal(M.maximumHeight(M.maximumHeightPosition(1200)), 1200);
});

test("shop products use the mobile catalog and omit a fabricated mobile platform", () => {
  assert.deepEqual(
    M.products.map((p) => p.id),
    ["adventurer_pouch", "shadow_chest", "warrior_pass", "dragons_hoard"],
  );
  for (const product of M.products) {
    const body = JSON.parse(M.payloadFor(product));
    assert.equal(body.item.pricePerItem, product.price);
    assert.equal(body.item.quantity, 1);
    assert.equal(body.user.id, "sample_user_001");
    assert.equal("platform" in body.user, false);
  }
});

test("shop rewards preserve inventory and apply every product grant", () => {
  let inventory = { gems: 0, boosters: 0 };
  const original = { ...inventory };
  for (const product of M.products) inventory = M.grant(inventory, product);
  assert.deepEqual(original, { gems: 0, boosters: 0 });
  assert.deepEqual(inventory, {
    gems: 13000,
    boosters: 3,
    epicSkin: true,
    battlePass: true,
    legendarySets: 1,
  });
});
