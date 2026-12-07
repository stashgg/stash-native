package com.stash.stashnative.sample;

import android.app.Activity;
import android.app.Dialog;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.List;

/** The Shop tab's settings and purchase-result modals, drawn in the shop's modal frame. */
final class ShopDialogs {

  // Measured from shop_modal_base.png (919 x 949): header band, title line and content insets.
  private static final float HEADER_END = 83f / 949f;
  private static final float TITLE_CENTER = 55.5f / 949f;
  private static final float BODY_TOP = 158f / 949f;
  private static final float SIDE_INSET = 28f / 919f;
  private static final float BOTTOM_INSET = 29f / 949f;

  private ShopDialogs() {}

  /** Lets the player pick card or browser checkout and the Link test account. */
  static Dialog showSettings(Activity activity, ShopInventory inventory, Runnable onSaved) {
    final boolean[] browser = {inventory.browserCheckout()};
    final boolean[] linkTest = {inventory.linkTestMode()};
    Frame frame = new Frame(activity, activity.getString(R.string.shop_settings_title), 1.5f);

    LinearLayout body = frame.body;
    body.addView(sectionLabel(activity, R.string.shop_checkout_mode));
    View[] modes = new View[2];
    Runnable[] refresh = new Runnable[1];
    modes[0] = optionRow(activity, R.string.shop_mode_in_app, R.string.shop_mode_in_app_detail,
        () -> {
          browser[0] = false;
          refresh[0].run();
        });
    modes[1] = optionRow(activity, R.string.shop_mode_browser, R.string.shop_mode_browser_detail,
        () -> {
          browser[0] = true;
          refresh[0].run();
        });
    body.addView(modes[0]);
    body.addView(modes[1]);
    body.addView(sectionLabel(activity, R.string.shop_account));
    View link = optionRow(activity, R.string.shop_link_test, R.string.shop_link_test_detail,
        () -> {
          linkTest[0] = !linkTest[0];
          refresh[0].run();
        });
    body.addView(link);
    refresh[0] = () -> {
      setSelected(modes[0], !browser[0]);
      setSelected(modes[1], browser[0]);
      setSelected(link, linkTest[0]);
    };
    refresh[0].run();

    Dialog dialog = frame.dialog;
    frame.footer.addView(gameButton(activity, R.drawable.shop_button_red, 0xFF6A0F1A,
        activity.getString(R.string.shop_cancel), dialog::dismiss), weighted());
    View gap = new View(activity);
    frame.footer.addView(gap, new LinearLayout.LayoutParams(dp(activity, 12), 1));
    frame.footer.addView(gameButton(activity, R.drawable.shop_button_green, 0xFF0F4C2A,
        activity.getString(R.string.shop_save), () -> {
          inventory.saveSettings(browser[0], linkTest[0]);
          dialog.dismiss();
          onSaved.run();
        }), weighted());
    dialog.show();
    return dialog;
  }

  /**
   * Shows the outcome of a purchase. On success {@code grants} lists what was delivered; on
   * failure {@code message} explains it.
   */
  static Dialog showResult(Activity activity, boolean success, ShopCatalog.Product product,
      List<ShopCatalog.Grant> grants, String message) {
    Frame frame = new Frame(activity, activity.getString(
        success ? R.string.shop_purchase_complete : R.string.shop_payment_failed), 1.25f);
    LinearLayout body = frame.body;
    body.setGravity(Gravity.CENTER_HORIZONTAL);

    final FrameLayout hero = new FrameLayout(activity);
    GradientDrawable heroBackground = new GradientDrawable();
    heroBackground.setShape(GradientDrawable.OVAL);
    heroBackground.setColor(success ? 0xFFFFEFC2 : 0xFFFFE0DC);
    heroBackground.setStroke(dp(activity, 4), success ? 0xFF6E4B1A : 0xFFB8302F);
    hero.setBackground(heroBackground);
    ImageView heroIcon = new ImageView(activity);
    heroIcon.setImageResource(product != null ? product.iconRes : R.drawable.shop_icon_tick);
    hero.addView(heroIcon, new FrameLayout.LayoutParams(
        dp(activity, 72), dp(activity, 72), Gravity.CENTER));
    LinearLayout.LayoutParams heroParams =
        new LinearLayout.LayoutParams(dp(activity, 110), dp(activity, 110));
    heroParams.topMargin = dp(activity, 4);
    heroParams.bottomMargin = dp(activity, 10);
    body.addView(hero, heroParams);

    if (product != null) {
      TextView name = text(activity, product.name, 0xFF2A1B4A, 18);
      name.setGravity(Gravity.CENTER);
      body.addView(name);
    }
    if (success && grants != null && !grants.isEmpty()) {
      LinearLayout list = new LinearLayout(activity);
      list.setOrientation(LinearLayout.HORIZONTAL);
      list.setGravity(Gravity.CENTER);
      for (ShopCatalog.Grant grant : grants) {
        list.addView(grantChip(activity, grant));
      }
      LinearLayout.LayoutParams listParams = new LinearLayout.LayoutParams(
          ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
      listParams.topMargin = dp(activity, 8);
      body.addView(list, listParams);
    }
    String subtitle;
    if (success) {
      if (grants == null || grants.isEmpty()) {
        subtitle = activity.getString(R.string.shop_items_added);
      } else if (grants.size() == 1) {
        subtitle = activity.getString(R.string.shop_item_delivered, grants.get(0).label);
      } else {
        subtitle = activity.getResources().getQuantityString(
            R.plurals.shop_items_delivered, grants.size(), grants.size());
      }
    } else {
      subtitle = message != null ? message : activity.getString(R.string.shop_failed_generic);
    }
    TextView subtitleView = text(activity, subtitle, 0xFF6B5538, 13);
    subtitleView.setGravity(Gravity.CENTER);
    LinearLayout.LayoutParams subtitleParams = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    subtitleParams.topMargin = dp(activity, 8);
    body.addView(subtitleView, subtitleParams);

    Dialog dialog = frame.dialog;
    frame.footer.addView(gameButton(activity,
        success ? R.drawable.shop_button_green : R.drawable.shop_button_yellow,
        success ? 0xFF0F4C2A : 0xFF7A4B00,
        activity.getString(success ? R.string.shop_awesome : R.string.shop_try_again),
        dialog::dismiss), weighted());
    dialog.show();
    return dialog;
  }

  /** A dialog whose content sits on the modal frame: title in the header, body, footer. */
  private static final class Frame {
    final Dialog dialog;
    final LinearLayout body;
    final LinearLayout footer;

    /** {@code heightRatio} is the frame's height over its width, capped by the screen. */
    Frame(Activity activity, String title, float heightRatio) {
      DisplayMetrics metrics = activity.getResources().getDisplayMetrics();
      boolean landscape = metrics.widthPixels > metrics.heightPixels;
      int margin = dp(activity, 24);
      int width = Math.min(metrics.widthPixels - margin * 2, dp(activity, landscape ? 520 : 380));
      final int height = Math.min(metrics.heightPixels - margin * 2,
          Math.round(width * heightRatio));

      dialog = new Dialog(activity);
      dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
      FrameLayout root = new FrameLayout(activity);
      root.setBackgroundResource(R.drawable.shop_modal_base);

      TextView titleView = text(activity, title, Color.WHITE, 18);
      titleView.setLetterSpacing(0.07f);
      titleView.setGravity(Gravity.CENTER);
      int titleHeight = Math.round(height * HEADER_END);
      FrameLayout.LayoutParams titleParams = new FrameLayout.LayoutParams(
          ViewGroup.LayoutParams.MATCH_PARENT, titleHeight, Gravity.TOP);
      // Center the title on the header band's text line, which sits a little below its middle.
      titleParams.topMargin = Math.round(height * TITLE_CENTER) - titleHeight / 2;
      root.addView(titleView, titleParams);

      int side = Math.round(width * SIDE_INSET) + dp(activity, 14);
      LinearLayout column = new LinearLayout(activity);
      column.setOrientation(LinearLayout.VERTICAL);
      column.setPadding(side, Math.round(height * BODY_TOP) + dp(activity, 8), side,
          Math.round(height * BOTTOM_INSET) + dp(activity, 14));
      ScrollView scroll = new ScrollView(activity);
      body = new LinearLayout(activity);
      body.setOrientation(LinearLayout.VERTICAL);
      scroll.addView(body, new ScrollView.LayoutParams(
          ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
      column.addView(scroll, new LinearLayout.LayoutParams(
          ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
      footer = new LinearLayout(activity);
      footer.setOrientation(LinearLayout.HORIZONTAL);
      LinearLayout.LayoutParams footerParams = new LinearLayout.LayoutParams(
          ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 52));
      footerParams.topMargin = dp(activity, 12);
      column.addView(footer, footerParams);
      root.addView(column, new FrameLayout.LayoutParams(
          ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

      dialog.setContentView(root, new ViewGroup.LayoutParams(width, height));
      Window window = dialog.getWindow();
      if (window != null) {
        window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        window.setLayout(width, height);
      }
    }
  }

  private static View optionRow(Activity activity, int titleRes, int detailRes, Runnable onTap) {
    LinearLayout row = new LinearLayout(activity);
    row.setOrientation(LinearLayout.HORIZONTAL);
    row.setGravity(Gravity.CENTER_VERTICAL);
    int pad = dp(activity, 12);
    row.setPadding(pad, pad, pad, pad);
    ImageView tick = new ImageView(activity);
    tick.setId(android.R.id.icon);
    row.addView(tick, new LinearLayout.LayoutParams(dp(activity, 26), dp(activity, 26)));
    LinearLayout texts = new LinearLayout(activity);
    texts.setOrientation(LinearLayout.VERTICAL);
    texts.addView(text(activity, activity.getString(titleRes), 0xFF5A4030, 15));
    TextView detail = text(activity, activity.getString(detailRes), 0xFF8B6E50, 12);
    detail.setTypeface(Typeface.DEFAULT);
    texts.addView(detail);
    LinearLayout.LayoutParams textParams = new LinearLayout.LayoutParams(0,
        ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
    textParams.setMarginStart(dp(activity, 12));
    row.addView(texts, textParams);
    row.setOnClickListener(v -> onTap.run());
    LinearLayout.LayoutParams rowParams = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    rowParams.bottomMargin = dp(activity, 8);
    row.setLayoutParams(rowParams);
    return row;
  }

  private static void setSelected(View row, boolean selected) {
    GradientDrawable background = new GradientDrawable();
    background.setColor(selected ? 0xFFFFE3A3 : 0xFFFFF6E0);
    background.setCornerRadius(dp(row.getContext(), 12));
    background.setStroke(dp(row.getContext(), 2.5f), selected ? 0xFFB97A12 : 0xFF8C6A3A);
    row.setBackground(background);
    row.setSelected(selected);
    ImageView tick = row.findViewById(android.R.id.icon);
    if (selected) {
      tick.setImageResource(R.drawable.shop_icon_tick);
      tick.setBackground(null);
    } else {
      tick.setImageDrawable(null);
      GradientDrawable box = new GradientDrawable();
      box.setColor(0xFFFFEBC0);
      box.setCornerRadius(dp(row.getContext(), 6));
      box.setStroke(dp(row.getContext(), 2), 0xFF8C6A3A);
      tick.setBackground(box);
    }
  }

  private static View sectionLabel(Activity activity, int labelRes) {
    TextView label = text(activity, activity.getString(labelRes), 0xFF5A4030, 13);
    label.setPadding(0, dp(activity, 6), 0, dp(activity, 8));
    return label;
  }

  private static View grantChip(Activity activity, ShopCatalog.Grant grant) {
    LinearLayout chip = new LinearLayout(activity);
    chip.setOrientation(LinearLayout.HORIZONTAL);
    chip.setGravity(Gravity.CENTER_VERTICAL);
    GradientDrawable background = new GradientDrawable();
    background.setColor(0xFFFFF6E0);
    background.setCornerRadius(dp(activity, 10));
    background.setStroke(dp(activity, 2), 0xFF8C6A3A);
    chip.setBackground(background);
    chip.setPadding(dp(activity, 8), dp(activity, 4), dp(activity, 10), dp(activity, 4));
    ImageView icon = new ImageView(activity);
    icon.setImageResource(grant.iconRes);
    chip.addView(icon, new LinearLayout.LayoutParams(dp(activity, 20), dp(activity, 20)));
    TextView label = text(activity, grant.label, 0xFF5A4030, 12);
    label.setPadding(dp(activity, 6), 0, 0, 0);
    chip.addView(label);
    LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    params.setMarginStart(dp(activity, 4));
    params.setMarginEnd(dp(activity, 4));
    chip.setLayoutParams(params);
    return chip;
  }

  private static View gameButton(Activity activity, int backgroundRes, int textColor,
      String label, Runnable onTap) {
    TextView button = text(activity, label, textColor, 16);
    button.setGravity(Gravity.CENTER);
    button.setBackgroundResource(backgroundRes);
    button.setOnClickListener(v -> onTap.run());
    return button;
  }

  private static TextView text(Activity activity, String value, int color, float sizeSp) {
    TextView text = new TextView(activity);
    text.setText(value);
    text.setTextColor(color);
    text.setTextSize(TypedValue.COMPLEX_UNIT_SP, sizeSp);
    text.setTypeface(Typeface.DEFAULT_BOLD);
    return text;
  }

  private static LinearLayout.LayoutParams weighted() {
    return new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f);
  }

  private static int dp(android.content.Context context, float value) {
    return Math.round(TypedValue.applyDimension(
        TypedValue.COMPLEX_UNIT_DIP, value, context.getResources().getDisplayMetrics()));
  }
}
