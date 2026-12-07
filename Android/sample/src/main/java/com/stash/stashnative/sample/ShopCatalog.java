package com.stash.stashnative.sample;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Products of the Shop tab, a mock game store. Each product buys through a real Stash checkout
 * link; the platform decides which checkout UI the test environment shows.
 */
final class ShopCatalog {

  /** External account id the shop checks out as. */
  static final String DEFAULT_USER_ID = "sample_user_001";

  /** External account id for trying account linking. */
  static final String LINK_TEST_USER_ID = "test_link";

  /** One product card. */
  static final class Product {
    final String id;
    final String name;
    final String price;
    final String platform;
    final String subhead;
    final int iconRes;
    final int cardRes;
    final int slotRes;

    Product(String id, String name, String price, String platform, String subhead, int iconRes,
        int cardRes, int slotRes) {
      this.id = id;
      this.name = name;
      this.price = price;
      this.platform = platform;
      this.subhead = subhead;
      this.iconRes = iconRes;
      this.cardRes = cardRes;
      this.slotRes = slotRes;
    }

    /** Price as shown on the buy button. */
    String priceLabel() {
      return "$" + price;
    }
  }

  /** One item a purchase delivers, for the result dialog. */
  static final class Grant {
    final String label;
    final int iconRes;

    Grant(String label, int iconRes) {
      this.label = label;
      this.iconRes = iconRes;
    }
  }

  static final List<Product> PRODUCTS = Collections.unmodifiableList(Arrays.asList(
      new Product("starter_pack", "Starter Pack", "4.99", "IOS", "Stripe-like UI",
          R.drawable.shop_icon_gem, R.drawable.shop_card_purple,
          R.drawable.shop_item_slot_purple),
      new Product("gold_chest", "Gold Chest", "19.99", "IOS", "Stripe-like UI",
          R.drawable.shop_icon_chest_ruby, R.drawable.shop_card_yellow,
          R.drawable.shop_item_slot_yellow),
      new Product("battle_pass", "Battle Pass", "9.99", "ANDROID", "Galleon-like UI",
          R.drawable.shop_icon_adventure, R.drawable.shop_card_green,
          R.drawable.shop_item_slot_green),
      new Product("mega_bundle", "Mega Bundle", "49.99", "ANDROID", "Galleon-like UI",
          R.drawable.shop_icon_store, R.drawable.shop_card_red,
          R.drawable.shop_item_slot_red)));

  private ShopCatalog() {}

  /**
   * Request body for /sdk/server/checkout_links/generate_quick_pay_url. In a real game the
   * backend builds and signs this; the sample does it in-app with the selected instance.
   */
  static String checkoutPayload(Product product, boolean linkTestMode) {
    try {
      JSONObject item = new JSONObject();
      item.put("id", product.id);
      item.put("name", product.name);
      item.put("pricePerItem", product.price);
      item.put("quantity", 1);
      JSONObject user = new JSONObject();
      user.put("id", linkTestMode ? LINK_TEST_USER_ID : DEFAULT_USER_ID);
      user.put("platform", product.platform);
      JSONObject body = new JSONObject();
      body.put("item", item);
      body.put("user", user);
      body.put("currency", "USD");
      body.put("regionCode", "US");
      return body.toString();
    } catch (JSONException e) {
      return "{}";
    }
  }

  /** What a purchase of the product delivers; {@link ShopInventory#grant} applies it. */
  static List<Grant> grantsFor(Product product) {
    List<Grant> grants = new ArrayList<>();
    switch (product.id) {
      case "starter_pack":
        grants.add(new Grant("500 Gems", R.drawable.shop_icon_gem));
        grants.add(new Grant("3 Boosters", R.drawable.shop_icon_coin));
        break;
      case "gold_chest":
        grants.add(new Grant("2,500 Gems", R.drawable.shop_icon_gem));
        grants.add(new Grant("Epic Skin", R.drawable.shop_icon_armor));
        break;
      case "battle_pass":
        grants.add(new Grant("Season XII Access", R.drawable.shop_icon_adventure));
        break;
      case "mega_bundle":
        grants.add(new Grant("10,000 Gems", R.drawable.shop_icon_gem));
        grants.add(new Grant("Legendary Set", R.drawable.shop_icon_store));
        break;
      default:
        grants.add(new Grant(product.name, product.iconRes));
        break;
    }
    return grants;
  }

  /** Short form for the top bar: 12,500 shows as 12.5K. */
  static String formatCount(int value) {
    if (value >= 10000) {
      double thousands = value / 1000.0;
      return thousands == Math.rint(thousands)
          ? ((int) thousands) + "K"
          : String.format(Locale.US, "%.1fK", thousands);
    }
    return Integer.toString(value);
  }
}
