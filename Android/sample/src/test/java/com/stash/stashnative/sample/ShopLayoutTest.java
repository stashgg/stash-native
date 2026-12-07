package com.stash.stashnative.sample;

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
import java.util.List;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.util.ReflectionHelpers;

/** The Shop's product cards never sit under its SDK version footnote. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk = 33)
public class ShopLayoutTest {

  @Test
  @Config(qualifiers = "w800dp-h400dp-land")
  public void landscapeCardsFitAboveTheFootnote() {
    assertCardsClearFootnote(false);
  }

  @Test
  @Config(qualifiers = "w640dp-h280dp-land")
  public void narrowLandscapeScrollsTheCardsClearOfTheFootnote() {
    assertCardsClearFootnote(true);
  }

  @Test
  @Config(qualifiers = "w400dp-h800dp-port")
  public void portraitScrollsTheCardsClearOfTheFootnote() {
    assertCardsClearFootnote(true);
  }

  private static void assertCardsClearFootnote(boolean scrollToEnd) {
    ActivityController<MainActivity> controller =
        Robolectric.buildActivity(MainActivity.class).setup();
    try {
      MainActivity activity = controller.get();
      BottomNavigationView nav = activity.findViewById(R.id.bottomNav);
      nav.setSelectedItemId(R.id.tab_shop);
      shadowOf(Looper.getMainLooper()).idle();
      ShopView shop = ReflectionHelpers.getField(activity, "shopView");
      shop.getRootView().requestLayout();
      shadowOf(Looper.getMainLooper()).idle();

      ScrollView scroll = find(shop, ScrollView.class).get(0);
      if (scrollToEnd) {
        scroll.scrollTo(0, Integer.MAX_VALUE);
        shadowOf(Looper.getMainLooper()).idle();
      }
      TextView footnote = null;
      for (TextView text : find(shop, TextView.class)) {
        if (text.getText().toString().startsWith("Stash Native SDK")) {
          footnote = text;
        }
      }
      assertNotNull(footnote);
      Rect footnoteRect = bounds(footnote);
      List<View> buttons = new ArrayList<>();
      for (ShopCatalog.Product product : ShopCatalog.PRODUCTS) {
        ArrayList<View> matches = new ArrayList<>();
        shop.findViewsWithText(matches, product.name + ", " + product.priceLabel(),
            View.FIND_VIEWS_WITH_CONTENT_DESCRIPTION);
        buttons.addAll(matches);
      }
      assertTrue("found the four price buttons", buttons.size() == ShopCatalog.PRODUCTS.size());
      for (View button : buttons) {
        Rect card = bounds((View) button.getParent());
        assertTrue("card " + card + " ends above footnote " + footnoteRect,
            card.bottom <= footnoteRect.top);
      }
    } finally {
      controller.pause().stop().destroy();
    }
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
