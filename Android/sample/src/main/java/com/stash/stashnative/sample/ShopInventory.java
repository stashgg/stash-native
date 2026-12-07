package com.stash.stashnative.sample;

import android.content.Context;
import android.content.SharedPreferences;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * The Shop tab's local state: what the player owns and the shop settings. A real game keeps the
 * inventory on its backend and grants items when Stash reports the order there.
 */
final class ShopInventory {

  private static final String PREFS_NAME = "StashNativeSampleShop";
  private static final String KEY_GEMS = "gems";
  private static final String KEY_BOOSTERS = "boosters";
  private static final String KEY_BATTLE_PASS = "battlePass";
  private static final String KEY_LEGENDARY_SETS = "legendarySets";
  private static final String KEY_SKINS = "skins";
  private static final String KEY_BROWSER_CHECKOUT = "browserCheckout";
  private static final String KEY_LINK_TEST = "linkTestMode";
  private static final String KEY_LANDSCAPE = "landscape";

  private final SharedPreferences prefs;

  ShopInventory(Context context) {
    prefs = context.getApplicationContext().getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
  }

  int gems() {
    return prefs.getInt(KEY_GEMS, 0);
  }

  int boosters() {
    return prefs.getInt(KEY_BOOSTERS, 0);
  }

  /** True when checkout opens in the in-game browser instead of the card. */
  boolean browserCheckout() {
    return prefs.getBoolean(KEY_BROWSER_CHECKOUT, false);
  }

  boolean linkTestMode() {
    return prefs.getBoolean(KEY_LINK_TEST, false);
  }

  /** True when the shop is locked to landscape, false for portrait. */
  boolean landscape() {
    return prefs.getBoolean(KEY_LANDSCAPE, false);
  }

  void saveSettings(boolean browserCheckout, boolean linkTestMode) {
    prefs.edit()
        .putBoolean(KEY_BROWSER_CHECKOUT, browserCheckout)
        .putBoolean(KEY_LINK_TEST, linkTestMode)
        .apply();
  }

  void setLandscape(boolean landscape) {
    prefs.edit().putBoolean(KEY_LANDSCAPE, landscape).apply();
  }

  /** Adds the product's items and returns them for the result dialog. */
  List<ShopCatalog.Grant> grant(ShopCatalog.Product product) {
    SharedPreferences.Editor edit = prefs.edit();
    switch (product.id) {
      case "starter_pack":
        edit.putInt(KEY_GEMS, gems() + 500).putInt(KEY_BOOSTERS, boosters() + 3);
        break;
      case "gold_chest":
        Set<String> skins = new HashSet<>(prefs.getStringSet(KEY_SKINS, new HashSet<>()));
        skins.add("Epic Skin");
        edit.putInt(KEY_GEMS, gems() + 2500).putStringSet(KEY_SKINS, skins);
        break;
      case "battle_pass":
        edit.putBoolean(KEY_BATTLE_PASS, true);
        break;
      case "mega_bundle":
        edit.putInt(KEY_GEMS, gems() + 10000)
            .putInt(KEY_LEGENDARY_SETS, prefs.getInt(KEY_LEGENDARY_SETS, 0) + 1);
        break;
      default:
        break;
    }
    edit.apply();
    return ShopCatalog.grantsFor(product);
  }
}
