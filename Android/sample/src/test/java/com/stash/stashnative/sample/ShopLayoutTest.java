package com.stash.stashnative.sample;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertTrue;
import static org.robolectric.Shadows.shadowOf;

import android.graphics.Rect;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ScrollView;
import android.widget.TextView;
import com.google.android.material.bottomnavigation.BottomNavigationView;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.util.ReflectionHelpers;

/**
 * The Sample Shop fills the window and lays its cards out for the screen: one row in landscape,
 * a 2x2 grid in portrait, the demo's card aspect ratio, and nothing under the footnote or the
 * bottom navigation.
 */
@RunWith(RobolectricTestRunner.class)
@Config(sdk = 33)
public class ShopLayoutTest {

  @Test
  @Config(qualifiers = "w800dp-h400dp-land")
  public void phoneLandscape() {
    check(true);
  }

  @Test
  @Config(qualifiers = "w640dp-h280dp-land")
  public void narrowLandscape() {
    check(true);
  }

  @Test
  @Config(qualifiers = "w400dp-h800dp-port")
  public void phonePortrait() {
    check(false);
  }

  @Test
  @Config(qualifiers = "w1280dp-h800dp-land")
  public void tabletLandscape() {
    check(true);
  }

  @Test
  @Config(qualifiers = "w800dp-h1280dp-port")
  public void tabletPortrait() {
    check(false);
  }

  private static void check(boolean landscape) {
    ActivityController<MainActivity> controller =
        Robolectric.buildActivity(MainActivity.class).setup();
    try {
      MainActivity activity = controller.get();
      BottomNavigationView nav = activity.findViewById(R.id.bottomNav);
      nav.setSelectedItemId(R.id.tab_shop);
      idle();
      ShopView shop = ReflectionHelpers.getField(activity, "shopView");
      View root = shop.getRootView();
      root.requestLayout();
      idle();

      // The background fills the window, behind the bottom navigation.
      Rect shopRect = bounds(shop);
      Rect navRect = bounds(nav);
      assertTrue("shop " + shopRect + " reaches under the navigation " + navRect,
          shopRect.bottom >= navRect.bottom && shopRect.top == 0);

      List<Rect> cards = cardBounds(shop);
      assertEquals(ShopCatalog.PRODUCTS.size(), cards.size());
      Set<Integer> tops = new HashSet<>();
      Set<Integer> lefts = new HashSet<>();
      for (Rect card : cards) {
        float aspect = card.width() / (float) card.height();
        assertTrue("card " + card + " keeps the 0.72 aspect, got " + aspect,
            Math.abs(aspect - ShopView.CARD_ASPECT) < 0.02f);
        tops.add(card.top);
        lefts.add(card.left);
      }
      if (landscape) {
        assertEquals("one row in landscape", 1, tops.size());
        int rowWidth = cards.get(cards.size() - 1).right - cards.get(0).left;
        assertTrue("row " + rowWidth + " within 70% of " + shopRect.width(),
            rowWidth <= shopRect.width() * 0.72f);
      } else {
        assertEquals("two columns in portrait", 2, lefts.size());
      }

      TextView footnote = footnote(shop);
      assertNotNull(footnote);
      Rect footnoteRect = bounds(footnote);
      assertTrue("footnote " + footnoteRect + " clears the navigation " + navRect,
          footnoteRect.bottom <= navRect.top);
      int barBottom = shop.getChildAt(2).getBottom() + shopRect.top;
      for (Rect card : cards) {
        assertTrue("card " + card + " starts below the top bar at " + barBottom,
            card.top >= barBottom);
      }
      // After scrolling to the end, no card is left under the footnote.
      find(shop, ScrollView.class).get(0).scrollTo(0, Integer.MAX_VALUE);
      idle();
      for (Rect card : cardBounds(shop)) {
        assertTrue("card " + card + " ends above footnote " + footnoteRect,
            card.bottom <= footnoteRect.top);
      }
    } finally {
      controller.pause().stop().destroy();
    }
  }

  private static void idle() {
    shadowOf(Looper.getMainLooper()).idle();
  }

  private static List<Rect> cardBounds(ShopView shop) {
    List<Rect> cards = new ArrayList<>();
    for (ShopCatalog.Product product : ShopCatalog.PRODUCTS) {
      ArrayList<View> matches = new ArrayList<>();
      shop.findViewsWithText(matches, product.name + ", " + product.priceLabel(),
          View.FIND_VIEWS_WITH_CONTENT_DESCRIPTION);
      for (View button : matches) {
        cards.add(bounds((View) button.getParent()));
      }
    }
    return cards;
  }

  private static TextView footnote(ShopView shop) {
    for (TextView text : find(shop, TextView.class)) {
      if (text.getText().toString().startsWith("Stash Native SDK")) {
        return text;
      }
    }
    return null;
  }

  private static Rect bounds(View view) {
    int[] location = new int[2];
    view.getLocationInWindow(location);
    return new Rect(location[0], location[1], location[0] + view.getWidth(),
        location[1] + view.getHeight());
  }

  private static <T extends View> List<T> find(View root, Class<T> type) {
    List<T> found = new ArrayList<>();
    if (type.isInstance(root)) {
      found.add(type.cast(root));
    }
    if (root instanceof ViewGroup) {
      ViewGroup group = (ViewGroup) root;
      for (int i = 0; i < group.getChildCount(); i++) {
        found.addAll(find(group.getChildAt(i), type));
      }
    }
    return found;
  }
}
