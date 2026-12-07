package com.stash.stashnative.sample;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import com.stash.stashnative.StashNative;
import java.util.ArrayList;
import java.util.List;

/**
 * The Shop tab: a mock game store in the style of the Stash Pay demo app. Tapping a price asks
 * the host to create a checkout link and open it; the host reports the result back.
 */
@SuppressLint("ViewConstructor") // Built in code with its inventory and listener, never inflated.
final class ShopView extends FrameLayout {

  /** What the shop asks its host to do. */
  interface Listener {
    void onBuy(ShopCatalog.Product product);

    void onToggleOrientation();

    void onOpenSettings();
  }

  private static final int BAR_COLOR = 0xFF1F1B2E;
  private static final int CHIP_COLOR = 0xFF13101F;
  private static final float CARD_ASPECT = 0.72f;
  /** Smallest landscape card height; below it the row scrolls instead of shrinking further. */
  private static final int MIN_CARD_HEIGHT_DP = 150;

  private final Listener listener;
  private final ShopInventory inventory;
  private final LinearLayout topBar;
  private final LinearLayout gemsChip;
  private final TextView gemsText;
  private final LinearLayout boostersChip;
  private final TextView boostersText;
  private final ImageView orientationIcon;
  private final LinearLayout grid;
  private final TextView footnote;
  private final List<CardViews> cards = new ArrayList<>();
  private int topInset;
  private int columns;
  private String busyProductId;

  /** Views of one product card that change with the busy state. */
  private static final class CardViews {
    final ShopCatalog.Product product;
    final View root;
    final TextView price;
    final ProgressBar spinner;

    CardViews(ShopCatalog.Product product, View root, TextView price, ProgressBar spinner) {
      this.product = product;
      this.root = root;
      this.price = price;
      this.spinner = spinner;
    }
  }

  ShopView(Context context, ShopInventory inventory, Listener listener) {
    super(context);
    this.inventory = inventory;
    this.listener = listener;

    addView(new ShopBackgroundView(context), matchParent());

    ScrollView scroll = new ScrollView(context);
    scroll.setClipToPadding(false);
    scroll.setFillViewport(true);
    grid = new LinearLayout(context);
    grid.setOrientation(LinearLayout.VERTICAL);
    scroll.addView(grid, new ScrollView.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
    addView(scroll, matchParent());

    topBar = new LinearLayout(context);
    topBar.setOrientation(LinearLayout.HORIZONTAL);
    topBar.setGravity(Gravity.CENTER_VERTICAL);
    GradientDrawable barBackground = new GradientDrawable();
    barBackground.setColor(BAR_COLOR);
    float radius = dp(28);
    barBackground.setCornerRadii(new float[] {0, 0, 0, 0, radius, radius, radius, radius});
    topBar.setBackground(barBackground);
    topBar.setElevation(dp(6));

    ImageView wordmark = new ImageView(context);
    wordmark.setImageResource(R.drawable.shop_stash_wordmark);
    // The wordmark takes the space the counts leave, up to its full size.
    wordmark.setScaleType(ImageView.ScaleType.FIT_START);
    wordmark.setContentDescription(context.getString(R.string.shop_brand));
    LinearLayout.LayoutParams wordmarkParams = new LinearLayout.LayoutParams(0, dp(28), 1f);
    wordmarkParams.setMarginEnd(dp(8));
    topBar.addView(wordmark, wordmarkParams);

    gemsText = new TextView(context);
    gemsChip = resourceChip(R.drawable.shop_icon_gem, gemsText, R.string.shop_gems);
    topBar.addView(gemsChip);
    boostersText = new TextView(context);
    boostersChip = resourceChip(R.drawable.shop_icon_coin, boostersText, R.string.shop_boosters);
    topBar.addView(boostersChip);

    orientationIcon = new ImageView(context);
    topBar.addView(iconChip(orientationIcon, v -> listener.onToggleOrientation()));
    ImageView settingsIcon = new ImageView(context);
    settingsIcon.setImageResource(R.drawable.shop_icon_settings);
    settingsIcon.setColorFilter(Color.WHITE);
    settingsIcon.setContentDescription(context.getString(R.string.shop_settings));
    View settingsChip = iconChip(settingsIcon, v -> listener.onOpenSettings());
    ((LinearLayout.LayoutParams) settingsChip.getLayoutParams()).setMarginStart(dp(8));
    topBar.addView(settingsChip);
    addView(topBar, new FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP));

    footnote = new TextView(context);
    footnote.setText(context.getString(R.string.shop_sdk_version, StashNative.getVersion()));
    footnote.setTextColor(0xFFEDE3FF);
    footnote.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
    footnote.setTypeface(Typeface.DEFAULT_BOLD);
    footnote.setPadding(dp(12), dp(5), dp(12), dp(5));
    GradientDrawable pill = new GradientDrawable();
    pill.setColor(0xCC1F1B2E);
    pill.setCornerRadius(dp(20));
    pill.setStroke(Math.max(1, dp(1.5f)), Color.BLACK);
    footnote.setBackground(pill);
    FrameLayout.LayoutParams footParams = new FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT,
        Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
    footParams.bottomMargin = dp(8);
    addView(footnote, footParams);

    refresh();
  }

  /** Status bar height; the bar draws behind the status bar and pads its content below it. */
  void setTopInset(int inset) {
    topInset = inset;
    topBar.setPadding(dp(16), inset + dp(8), dp(12), dp(12));
    updateGridPadding();
  }

  /** Re-reads the inventory and the orientation lock. */
  void refresh() {
    int gems = inventory.gems();
    int boosters = inventory.boosters();
    gemsText.setText(ShopCatalog.formatCount(gems));
    boostersText.setText(ShopCatalog.formatCount(boosters));
    gemsChip.setVisibility(gems > 0 ? VISIBLE : GONE);
    boostersChip.setVisibility(boosters > 0 ? VISIBLE : GONE);
    boolean landscape = inventory.landscape();
    orientationIcon.setImageResource(
        landscape ? R.drawable.ic_shop_lock_landscape : R.drawable.ic_shop_lock_portrait);
    orientationIcon.setContentDescription(getContext().getString(
        landscape ? R.string.shop_lock_landscape : R.string.shop_lock_portrait));
  }

  /** Shows a spinner on the product being bought and disables the others; null clears it. */
  void setBusy(String productId) {
    busyProductId = productId;
    for (CardViews card : cards) {
      boolean busy = card.product.id.equals(productId);
      card.spinner.setVisibility(busy ? VISIBLE : GONE);
      card.price.setVisibility(busy ? INVISIBLE : VISIBLE);
      card.root.setEnabled(productId == null);
      card.root.setAlpha(productId == null || busy ? 1f : 0.6f);
    }
  }

  @Override
  protected void onSizeChanged(int w, int h, int oldw, int oldh) {
    super.onSizeChanged(w, h, oldw, oldh);
    columns = w >= h ? ShopCatalog.PRODUCTS.size() : 2;
    // Card sizes depend on the height too. Rebuilding during layout must wait for this pass.
    post(this::buildGrid);
  }

  private void buildGrid() {
    grid.removeAllViews();
    cards.clear();
    int width = getWidth();
    boolean wide = columns > 2;
    int spacing = dp(wide ? 12 : 16);
    int sidePadding = wide ? (int) (width * 0.10f) : dp(28);
    grid.setPadding(sidePadding, grid.getPaddingTop(), sidePadding, grid.getPaddingBottom());
    int cardWidth = (width - sidePadding * 2 - spacing * (columns - 1)) / columns;
    int cardHeight = (int) (cardWidth / CARD_ASPECT);
    if (wide) {
      // One row in landscape: fit it between the bar and the footnote, centered. On a very
      // short screen keep the cards readable and let the row scroll clear of the footnote.
      int available = getHeight() - (topInset + dp(66) + dp(8)) - footnoteClearance();
      if (cardHeight > available) {
        cardHeight = Math.max(available, dp(MIN_CARD_HEIGHT_DP));
        cardWidth = (int) (cardHeight * CARD_ASPECT);
        sidePadding = (width - cardWidth * columns - spacing * (columns - 1)) / 2;
        grid.setPadding(sidePadding, grid.getPaddingTop(), sidePadding, grid.getPaddingBottom());
      }
    }
    LinearLayout row = null;
    for (int i = 0; i < ShopCatalog.PRODUCTS.size(); i++) {
      if (i % columns == 0) {
        row = new LinearLayout(getContext());
        row.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams rowParams = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, cardHeight);
        if (i > 0) {
          rowParams.topMargin = spacing;
        }
        grid.addView(row, rowParams);
      }
      LinearLayout.LayoutParams cardParams = new LinearLayout.LayoutParams(cardWidth, cardHeight);
      if (i % columns != 0) {
        cardParams.setMarginStart(spacing);
      }
      row.addView(productCard(ShopCatalog.PRODUCTS.get(i)), cardParams);
    }
    updateGridPadding();
    setBusy(busyProductId);
  }

  private void updateGridPadding() {
    // Content scrolls under the bar; start it just below the bar and stop above the footnote.
    int barHeight = topInset + dp(66);
    grid.setPadding(grid.getPaddingLeft(), barHeight + dp(8), grid.getPaddingRight(),
        footnoteClearance());
  }

  /** Space the footnote takes at the bottom, with a gap above it; an estimate until measured. */
  private int footnoteClearance() {
    int height = footnote.getHeight() > 0 ? footnote.getHeight() : dp(26);
    return height + ((LayoutParams) footnote.getLayoutParams()).bottomMargin + dp(8);
  }

  private View productCard(ShopCatalog.Product product) {
    Context context = getContext();
    LinearLayout card = new LinearLayout(context);
    card.setOrientation(LinearLayout.VERTICAL);
    card.setBackgroundResource(product.cardRes);
    card.setPadding(dp(14), dp(18), dp(14), dp(16));

    TextView name = new TextView(context);
    name.setText(product.name);
    name.setTextColor(Color.WHITE);
    name.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
    name.setTypeface(Typeface.DEFAULT_BOLD);
    name.setShadowLayer(dp(2), 0, dp(1), 0x88000000);
    name.setGravity(Gravity.CENTER);
    name.setSingleLine(true);
    name.setEllipsize(TextUtils.TruncateAt.END);
    card.addView(name, weighted(20));

    FrameLayout slot = new FrameLayout(context);
    ImageView slotImage = new ImageView(context);
    slotImage.setImageResource(product.slotRes);
    slotImage.setScaleType(ImageView.ScaleType.FIT_CENTER);
    slot.addView(slotImage, matchParent());
    ImageView icon = new ImageView(context);
    icon.setImageResource(product.iconRes);
    icon.setScaleType(ImageView.ScaleType.FIT_CENTER);
    icon.setPadding(dp(14), dp(14), dp(14), dp(14));
    slot.addView(icon, matchParent());
    LinearLayout.LayoutParams slotParams = weighted(48);
    slotParams.topMargin = dp(6);
    card.addView(slot, slotParams);

    TextView subhead = new TextView(context);
    subhead.setText(product.subhead);
    subhead.setTextColor(0xFF6E5230);
    subhead.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
    subhead.setTypeface(Typeface.DEFAULT_BOLD);
    subhead.setGravity(Gravity.CENTER);
    subhead.setSingleLine(true);
    card.addView(subhead, weighted(12));

    FrameLayout button = new FrameLayout(context);
    button.setBackgroundResource(R.drawable.shop_button_yellow);
    TextView price = new TextView(context);
    price.setText(product.priceLabel());
    price.setTextColor(0xFF7A4B00);
    price.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
    price.setTypeface(Typeface.DEFAULT_BOLD);
    price.setGravity(Gravity.CENTER);
    button.addView(price, matchParent());
    ProgressBar spinner = new ProgressBar(context);
    spinner.setVisibility(GONE);
    button.addView(spinner, new FrameLayout.LayoutParams(dp(22), dp(22), Gravity.CENTER));
    button.setContentDescription(product.name + ", " + product.priceLabel());
    button.setOnClickListener(v -> {
      if (busyProductId == null) {
        listener.onBuy(product);
      }
    });
    LinearLayout.LayoutParams buttonParams = weighted(24);
    buttonParams.topMargin = dp(2);
    card.addView(button, buttonParams);

    cards.add(new CardViews(product, button, price, spinner));
    return card;
  }

  private LinearLayout resourceChip(int iconRes, TextView value, int labelRes) {
    LinearLayout chip = new LinearLayout(getContext());
    chip.setOrientation(LinearLayout.HORIZONTAL);
    chip.setGravity(Gravity.CENTER_VERTICAL);
    chip.setBackground(chipBackground());
    chip.setPadding(dp(10), 0, dp(12), 0);
    chip.setContentDescription(getContext().getString(labelRes));
    ImageView icon = new ImageView(getContext());
    icon.setImageResource(iconRes);
    chip.addView(icon, new LinearLayout.LayoutParams(dp(22), dp(22)));
    value.setTextColor(Color.WHITE);
    value.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
    value.setTypeface(Typeface.DEFAULT_BOLD);
    LinearLayout.LayoutParams valueParams = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    valueParams.setMarginStart(dp(6));
    chip.addView(value, valueParams);
    LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, dp(46));
    params.setMarginEnd(dp(8));
    chip.setLayoutParams(params);
    return chip;
  }

  private View iconChip(ImageView icon, OnClickListener onClick) {
    FrameLayout chip = new FrameLayout(getContext());
    chip.setBackground(chipBackground());
    chip.addView(icon, new FrameLayout.LayoutParams(dp(24), dp(24), Gravity.CENTER));
    chip.setOnClickListener(onClick);
    chip.setLayoutParams(new LinearLayout.LayoutParams(dp(46), dp(46)));
    return chip;
  }

  private GradientDrawable chipBackground() {
    GradientDrawable background = new GradientDrawable();
    background.setColor(CHIP_COLOR);
    background.setCornerRadius(dp(12));
    background.setStroke(dp(2), Color.BLACK);
    return background;
  }

  private static LinearLayout.LayoutParams weighted(float weight) {
    return new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, weight);
  }

  private static FrameLayout.LayoutParams matchParent() {
    return new FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
  }

  private int dp(float value) {
    return Math.round(TypedValue.applyDimension(
        TypedValue.COMPLEX_UNIT_DIP, value, getResources().getDisplayMetrics()));
  }
}
