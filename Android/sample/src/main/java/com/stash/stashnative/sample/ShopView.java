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
 * The Sample Shop tab: a mock game store in the style of the Stash Pay demo app. It fills the
 * whole screen, behind the status bar and the bottom navigation, and keeps its content inside
 * the insets it is given. Tapping a price asks the host to create a checkout link and open it.
 *
 * <p>Layout: in landscape the four cards sit in one centered row, each about 47% of the screen
 * height tall and the row at most 70% of the width; in portrait they form a 2x2 grid that fits
 * the width and scrolls only when it cannot fit. Cards keep the demo's 0.72 aspect ratio, and one
 * scale factor, derived from the card width, sizes the cards' text, the top bar and the footnote.
 */
@SuppressLint("ViewConstructor") // Built in code with its inventory and listener, never inflated.
final class ShopView extends FrameLayout {

  /** What the shop asks its host to do. */
  interface Listener {
    void onBuy(ShopCatalog.Product product);
  }

  static final float CARD_ASPECT = 0.72f;
  /** Card width, in dp, at which the scale factor is 1. */
  private static final float REFERENCE_CARD_WIDTH_DP = 150f;
  /** Smallest card height in dp; below it the cards scroll instead of shrinking. */
  private static final float MIN_CARD_HEIGHT_DP = 150f;
  private static final int BAR_COLOR = 0xFF1F1B2E;
  private static final int CHIP_COLOR = 0xFF13101F;

  private final Listener listener;
  private final ShopInventory inventory;
  private final ScrollView scroll;
  private final FrameLayout content;
  private final List<CardViews> cards = new ArrayList<>();
  private View topBar;
  private TextView footnote;
  private int insetLeft;
  private int insetTop;
  private int insetRight;
  private int insetBottom;
  private float scale = 1f;
  private String busyProductId;

  /** Views of one product card that change with the busy state. */
  private static final class CardViews {
    final ShopCatalog.Product product;
    final View button;
    final TextView price;
    final ProgressBar spinner;

    CardViews(ShopCatalog.Product product, View button, TextView price, ProgressBar spinner) {
      this.product = product;
      this.button = button;
      this.price = price;
      this.spinner = spinner;
    }
  }

  ShopView(Context context, ShopInventory inventory, Listener listener) {
    super(context);
    this.inventory = inventory;
    this.listener = listener;
    addView(new ShopBackgroundView(context), matchParent());
    scroll = new ScrollView(context);
    scroll.setClipToPadding(false);
    scroll.setFillViewport(true);
    content = new FrameLayout(context);
    scroll.addView(content, new ScrollView.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
    addView(scroll, matchParent());
  }

  /**
   * Space the shop must keep its content out of: the status bar on top, a cutout or side
   * navigation on the sides, and the bottom navigation below. The background still fills it.
   */
  void setInsets(int left, int top, int right, int bottom) {
    if (left == insetLeft && top == insetTop && right == insetRight && bottom == insetBottom) {
      return;
    }
    insetLeft = left;
    insetTop = top;
    insetRight = right;
    insetBottom = bottom;
    post(this::layoutShop);
  }

  /** Re-reads the inventory into the top bar. */
  void refresh() {
    if (getWidth() > 0) {
      layoutShop();
    }
  }

  /** Shows a spinner on the product being bought and disables the others; null clears it. */
  void setBusy(String productId) {
    busyProductId = productId;
    for (CardViews card : cards) {
      boolean busy = card.product.id.equals(productId);
      card.spinner.setVisibility(busy ? VISIBLE : GONE);
      card.price.setVisibility(busy ? INVISIBLE : VISIBLE);
      card.button.setEnabled(productId == null);
      ((View) card.button.getParent()).setAlpha(productId == null || busy ? 1f : 0.6f);
    }
  }

  /** The scale factor of the current layout; 1 at a 150 dp card. */
  float scale() {
    return scale;
  }

  @Override
  protected void onSizeChanged(int w, int h, int oldw, int oldh) {
    super.onSizeChanged(w, h, oldw, oldh);
    // Sizes depend on both dimensions. Rebuilding during layout must wait for this pass.
    post(this::layoutShop);
  }

  /** Sizes the cards for the current screen, derives the scale and rebuilds every part with it. */
  private void layoutShop() {
    int width = getWidth();
    int height = getHeight();
    if (width == 0 || height == 0) {
      return;
    }
    boolean landscape = width >= height;
    int usableWidth = width - insetLeft - insetRight;
    float cardWidth;
    float maxCardWidth;
    if (landscape) {
      float cardHeight = height * 0.47f;
      cardWidth = cardHeight * CARD_ASPECT;
      // Row of four with gaps of 12% of a card: at most 70% of the usable width.
      maxCardWidth = usableWidth * 0.70f / (4 + 3 * 0.12f);
      cardWidth = Math.min(cardWidth, maxCardWidth);
    } else {
      float side = Math.max(usableWidth * 0.07f, dp(16));
      float gap = usableWidth * 0.04f;
      maxCardWidth = (usableWidth - side * 2 - gap) / 2;
      cardWidth = maxCardWidth;
    }
    scale = Math.max(0.75f, Math.min(1.6f, cardWidth / dp(REFERENCE_CARD_WIDTH_DP)));
    // The top bar and footnote follow the same factor, held to a narrower range.
    float barScale = Math.max(0.85f, Math.min(1.3f, scale));

    buildTopBar(barScale);
    buildFootnote(barScale);
    int barBottom = insetTop + Math.round(px(66, barScale));
    footnote.measure(MeasureSpec.UNSPECIFIED, MeasureSpec.UNSPECIFIED);
    int footnoteTop =
        height - insetBottom - Math.round(px(8, barScale)) - footnote.getMeasuredHeight();
    float top = barBottom + px(8, barScale);
    float available = footnoteTop - px(8, barScale) - top;

    int columns = landscape ? ShopCatalog.PRODUCTS.size() : 2;
    int rows = (ShopCatalog.PRODUCTS.size() + columns - 1) / columns;
    float gapRatio = landscape ? 0.12f : 0.10f;
    float cardHeight = cardWidth / CARD_ASPECT;
    float gridHeight = rows * cardHeight + (rows - 1) * cardWidth * gapRatio;
    if (gridHeight > available) {
      // Shrink to fit the height, but keep the cards readable; below that the grid scrolls.
      float fitHeight = (available - (rows - 1) * cardWidth * gapRatio) / rows;
      cardHeight = Math.max(fitHeight, dp(MIN_CARD_HEIGHT_DP));
      // Never wider than the width allows, even at the minimum height.
      cardWidth = Math.min(cardHeight * CARD_ASPECT, maxCardWidth);
      cardHeight = cardWidth / CARD_ASPECT;
      scale = Math.max(0.75f, Math.min(1.6f, cardWidth / dp(REFERENCE_CARD_WIDTH_DP)));
    }
    float gap = cardWidth * gapRatio;
    gridHeight = rows * cardHeight + (rows - 1) * gap;
    float gridWidth = columns * cardWidth + (columns - 1) * gap;
    float left = insetLeft + (usableWidth - gridWidth) / 2;
    float gridTop = top + Math.max(0, (available - gridHeight) / 2);

    content.removeAllViews();
    cards.clear();
    for (int i = 0; i < ShopCatalog.PRODUCTS.size(); i++) {
      FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
          Math.round(cardWidth), Math.round(cardHeight));
      params.leftMargin = Math.round(left + (i % columns) * (cardWidth + gap));
      params.topMargin = Math.round(gridTop + (i / columns) * (cardHeight + gap));
      content.addView(productCard(ShopCatalog.PRODUCTS.get(i), cardWidth), params);
    }
    // Scroll range: the grid plus the space under it down to the footnote's top edge.
    content.setMinimumHeight(Math.round(gridTop + gridHeight + (height - footnoteTop)
        + px(8, barScale)));
    setBusy(busyProductId);
  }

  private void buildTopBar(float barScale) {
    if (topBar != null) {
      removeView(topBar);
    }
    LinearLayout bar = new LinearLayout(getContext());
    bar.setOrientation(LinearLayout.HORIZONTAL);
    bar.setGravity(Gravity.CENTER_VERTICAL);
    GradientDrawable background = new GradientDrawable();
    background.setColor(BAR_COLOR);
    float radius = px(28, barScale);
    background.setCornerRadii(new float[] {0, 0, 0, 0, radius, radius, radius, radius});
    bar.setBackground(background);
    bar.setElevation(dp(6));
    bar.setPadding(insetLeft + Math.round(px(16, barScale)),
        insetTop + Math.round(px(10, barScale)),
        insetRight + Math.round(px(12, barScale)), Math.round(px(10, barScale)));

    ImageView wordmark = new ImageView(getContext());
    wordmark.setImageResource(R.drawable.shop_stash_wordmark);
    // The wordmark takes the space the counts leave, up to its full size.
    wordmark.setScaleType(ImageView.ScaleType.FIT_START);
    wordmark.setContentDescription(getContext().getString(R.string.shop_brand));
    LinearLayout.LayoutParams wordmarkParams = new LinearLayout.LayoutParams(
        0, Math.round(px(28, barScale)), 1f);
    wordmarkParams.setMarginEnd(Math.round(px(8, barScale)));
    bar.addView(wordmark, wordmarkParams);
    addResourceChip(bar, R.drawable.shop_icon_gem, inventory.gems(), R.string.shop_gems, barScale);
    addResourceChip(bar, R.drawable.shop_icon_coin, inventory.boosters(), R.string.shop_boosters,
        barScale);
    LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, insetTop + Math.round(px(66, barScale)));
    // Above the scrolling cards, below the footnote.
    addView(bar, indexOfChild(scroll) + 1,
        new FrameLayout.LayoutParams(params.width, params.height, Gravity.TOP));
    topBar = bar;
  }

  private void addResourceChip(LinearLayout bar, int iconRes, int value, int labelRes,
      float barScale) {
    if (value <= 0) {
      return;
    }
    LinearLayout chip = new LinearLayout(getContext());
    chip.setOrientation(LinearLayout.HORIZONTAL);
    chip.setGravity(Gravity.CENTER_VERTICAL);
    GradientDrawable background = new GradientDrawable();
    background.setColor(CHIP_COLOR);
    background.setCornerRadius(px(12, barScale));
    background.setStroke(dp(2), Color.BLACK);
    chip.setBackground(background);
    chip.setPadding(Math.round(px(10, barScale)), 0, Math.round(px(12, barScale)), 0);
    chip.setContentDescription(getContext().getString(labelRes) + " " + value);
    ImageView icon = new ImageView(getContext());
    icon.setImageResource(iconRes);
    int iconSize = Math.round(px(22, barScale));
    chip.addView(icon, new LinearLayout.LayoutParams(iconSize, iconSize));
    TextView text = label(ShopCatalog.formatCount(value), Color.WHITE, 15, barScale);
    LinearLayout.LayoutParams textParams = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    textParams.setMarginStart(Math.round(px(6, barScale)));
    chip.addView(text, textParams);
    LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, Math.round(px(46, barScale)));
    params.setMarginStart(Math.round(px(8, barScale)));
    bar.addView(chip, params);
  }

  private void buildFootnote(float barScale) {
    if (footnote != null) {
      removeView(footnote);
    }
    footnote = label(getContext().getString(R.string.shop_sdk_version, StashNative.getVersion()),
        0xFFEDE3FF, 11, barScale);
    int horizontal = Math.round(px(12, barScale));
    int vertical = Math.round(px(5, barScale));
    footnote.setPadding(horizontal, vertical, horizontal, vertical);
    GradientDrawable pill = new GradientDrawable();
    pill.setColor(0xCC1F1B2E);
    pill.setCornerRadius(px(20, barScale));
    pill.setStroke(Math.max(1, dp(1.5f)), Color.BLACK);
    footnote.setBackground(pill);
    FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT,
        Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
    params.bottomMargin = insetBottom + Math.round(px(8, barScale));
    addView(footnote, params);
  }

  private View productCard(ShopCatalog.Product product, float cardWidth) {
    Context context = getContext();
    LinearLayout card = new LinearLayout(context);
    card.setOrientation(LinearLayout.VERTICAL);
    card.setBackgroundResource(product.cardRes);
    card.setPadding(Math.round(px(14, scale)), Math.round(px(18, scale)),
        Math.round(px(14, scale)), Math.round(px(16, scale)));

    TextView name = label(product.name, Color.WHITE, 15, scale);
    name.setShadowLayer(px(2, scale), 0, px(1, scale), 0x88000000);
    name.setGravity(Gravity.CENTER);
    name.setSingleLine(true);
    name.setEllipsize(TextUtils.TruncateAt.END);
    fitWidth(name, cardWidth - px(28, scale));
    card.addView(name, weighted(20));

    FrameLayout slot = new FrameLayout(context);
    ImageView slotImage = new ImageView(context);
    slotImage.setImageResource(product.slotRes);
    slotImage.setScaleType(ImageView.ScaleType.FIT_CENTER);
    slot.addView(slotImage, matchParent());
    ImageView icon = new ImageView(context);
    icon.setImageResource(product.iconRes);
    icon.setScaleType(ImageView.ScaleType.FIT_CENTER);
    int iconPadding = Math.round(px(14, scale));
    icon.setPadding(iconPadding, iconPadding, iconPadding, iconPadding);
    slot.addView(icon, matchParent());
    LinearLayout.LayoutParams slotParams = weighted(48);
    slotParams.topMargin = Math.round(px(6, scale));
    card.addView(slot, slotParams);

    TextView subhead = label(product.subhead, 0xFF6E5230, 11, scale);
    subhead.setGravity(Gravity.CENTER);
    subhead.setSingleLine(true);
    card.addView(subhead, weighted(12));

    FrameLayout button = new FrameLayout(context);
    button.setBackgroundResource(R.drawable.shop_button_yellow);
    TextView price = label(product.priceLabel(), 0xFF7A4B00, 16, scale);
    price.setGravity(Gravity.CENTER);
    button.addView(price, matchParent());
    ProgressBar spinner = new ProgressBar(context);
    spinner.setVisibility(GONE);
    int spinnerSize = Math.round(px(22, scale));
    button.addView(spinner, new FrameLayout.LayoutParams(spinnerSize, spinnerSize, Gravity.CENTER));
    button.setContentDescription(product.name + ", " + product.priceLabel());
    button.setOnClickListener(v -> {
      if (busyProductId == null) {
        listener.onBuy(product);
      }
    });
    LinearLayout.LayoutParams buttonParams = weighted(24);
    buttonParams.topMargin = Math.round(px(2, scale));
    card.addView(button, buttonParams);

    cards.add(new CardViews(product, button, price, spinner));
    return card;
  }

  /** Bold text sized in scaled dp, so the shop scales with the screen, not the font setting. */
  private TextView label(String value, int color, float sizeDp, float factor) {
    TextView text = new TextView(getContext());
    text.setText(value);
    text.setTextColor(color);
    text.setTypeface(Typeface.DEFAULT_BOLD);
    text.setTextSize(TypedValue.COMPLEX_UNIT_PX, px(sizeDp, factor));
    text.setIncludeFontPadding(false);
    return text;
  }

  /** Shrinks the text, down to 70% of its size, until it fits {@code width} on one line. */
  private static void fitWidth(TextView text, float width) {
    float size = text.getTextSize();
    float needed = text.getPaint().measureText(text.getText().toString());
    if (needed > width && needed > 0) {
      text.setTextSize(TypedValue.COMPLEX_UNIT_PX, size * Math.max(0.7f, width / needed));
    }
  }

  private static LinearLayout.LayoutParams weighted(float weight) {
    return new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, weight);
  }

  private static FrameLayout.LayoutParams matchParent() {
    return new FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
  }

  /** {@code value} dp times {@code factor}, in pixels. */
  private float px(float value, float factor) {
    return TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value * factor,
        getResources().getDisplayMetrics());
  }

  private int dp(float value) {
    return Math.round(px(value, 1f));
  }
}
