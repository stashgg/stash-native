package com.stash.stashnative.sample;

import android.Manifest;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.TextUtils;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.widget.TextView;
import androidx.activity.OnBackPressedCallback;
import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.contract.ActivityResultContracts;
import androidx.appcompat.app.AppCompatActivity;
import androidx.coordinatorlayout.widget.CoordinatorLayout;
import androidx.core.content.ContextCompat;
import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;
import androidx.lifecycle.ViewModelProvider;
import androidx.lifecycle.ViewModelProvider.AndroidViewModelFactory;
import androidx.recyclerview.widget.LinearLayoutManager;
import com.stash.stashnative.StashNative;
import com.stash.stashnative.sample.databinding.ActivityMainBinding;
import java.io.OutputStream;
import java.lang.ref.WeakReference;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.Executors;
import org.json.JSONObject;

/**
 * Sample activity demonstrating StashNative integration.
 */
public class MainActivity extends AppCompatActivity {

  private static final String TAG = "StashNativeDemo";
  private static final String CHECKOUT_PATH = "/sdk/server/checkout_links/generate_quick_pay_url";
  private static final String WEBSHOP_PATH = "/sdk/server/generate_url";
  private static final int NETWORK_TIMEOUT_MS = 15000;

  /** A stashdemo:// link forwarded by {@link DeepLinkActivity}. */
  static final String EXTRA_DEEP_LINK = "com.stash.stashnative.sample.DEEP_LINK";

  /** The live instance, so a deeplink that arrives over an open card is shown in place. */
  private static WeakReference<MainActivity> current = new WeakReference<>(null);

  private ActivityMainBinding binding;
  private MainViewModel viewModel;
  private StashNative.StashNativeListener sdkListener;
  private SettingsAdapter adapter;
  private OnBackPressedCallback backToParent;
  private volatile boolean destroyed;
  private volatile int requestGeneration;

  /** Completions that passed the lifetime guard and reached the UI branch (tests observe). */
  int acceptedCompletions;

  /** Card opens that passed presentCard's guard (tests observe). */
  int cardOpenRequests;
  private volatile HttpURLConnection activeConnection;

  // Shop tab: the mock store, its saved state, and the purchase waiting for a checkout result.
  private ShopView shopView;
  private ShopInventory shopInventory;
  private boolean shopVisible;
  private ShopCatalog.Product shopPending;
  private boolean shopRequestInFlight;
  private int statusBarInset;
  private java.util.concurrent.Future<?> pendingRequest;
  private java.util.concurrent.Future<?> pendingBackdropLoad;
  private int backdropLoadGeneration;

  private final java.util.concurrent.ExecutorService networkExecutor =
      Executors.newSingleThreadExecutor();
  private final java.util.concurrent.ExecutorService backdropExecutor =
      Executors.newSingleThreadExecutor();
  private final ActivityResultLauncher<String[]> backdropPicker = registerForActivityResult(
      new ActivityResultContracts.OpenDocument(), uri -> {
        if (uri != null) {
          loadBackdropImage(uri);
        }
      });

  /** Open waiting on the notification permission answer; runs whatever the answer. */
  private Runnable afterNotificationPermission;
  private boolean notificationPermissionRequested;
  private final ActivityResultLauncher<String> notificationPermission = registerForActivityResult(
      new ActivityResultContracts.RequestPermission(), granted -> {
        Runnable action = afterNotificationPermission;
        afterNotificationPermission = null;
        if (action != null && !isFinishing() && !isDestroyed()) {
          action.run();
        }
      });

  @Override
  protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);

    // Debug builds only: allow chrome://inspect and Appium to inspect checkout webviews.
    if (BuildConfig.DEBUG) {
      StashNative.setInspectableWebViewsEnabled(true);
    }

    binding = ActivityMainBinding.inflate(getLayoutInflater());
    setContentView(binding.getRoot());
    WindowCompat.setDecorFitsSystemWindows(getWindow(), false);
    ViewCompat.setOnApplyWindowInsetsListener(binding.getRoot(), (view, insets) -> {
      Insets bars = insets.getInsets(WindowInsetsCompat.Type.systemBars()
          | WindowInsetsCompat.Type.displayCutout());
      statusBarInset = bars.top;
      // The Shop's dark top bar runs behind the status bar and pads its own content below it.
      view.setPadding(bars.left, shopVisible ? 0 : bars.top, bars.right, bars.bottom);
      if (shopView != null) {
        shopView.setTopInset(bars.top);
      }
      boolean dark = (getResources().getConfiguration().uiMode
          & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
      WindowInsetsControllerCompat controller =
          WindowCompat.getInsetsController(getWindow(), view);
      controller.setAppearanceLightStatusBars(!dark && !shopVisible);
      controller.setAppearanceLightNavigationBars(!dark);
      return WindowInsetsCompat.CONSUMED;
    });

    viewModel = new ViewModelProvider(
        this, AndroidViewModelFactory.getInstance(getApplication())).get(MainViewModel.class);
    if (viewModel.credentialsAreSessionOnly()) {
      android.widget.Toast.makeText(this, R.string.credentials_session_only,
          android.widget.Toast.LENGTH_LONG).show();
    }
    adapter = new SettingsAdapter(viewModel, new SettingsAdapter.Callbacks() {
      @Override
      public void onOpenScanner() {
        cancelPendingRequest();
        StashNative.getInstance().openScanner(MainActivity.this, viewModel.getScannerConfig());
      }

      @Override
      public void onOpenCard() {
        withNotificationPermission(() -> openCard());
      }

      @Override
      public void onOpenBrowser() {
        withNotificationPermission(() -> openBrowser());
      }

      @Override
      public void onGenerateCheckout() {
        withNotificationPermission(() -> generateCheckout());
      }

      @Override
      public void onGenerateCheckoutForBrowser() {
        withNotificationPermission(() -> generateCheckoutForBrowser());
      }

      @Override
      public void onOpenWebshopForBrowser() {
        withNotificationPermission(() -> openWebshopForBrowser());
      }

      @Override
      public void onLockLandscapeChanged(boolean on) {
        viewModel.setLockLandscape(on);
        applyOrientationLock();
      }

      @Override
      public void onKeepAliveChanged(boolean on) {
        viewModel.setKeepAliveEnabled(on);
        syncKeepAlive();
      }

      @Override
      public void onDeleteInstance() {
        confirmDeleteInstance();
      }

      @Override
      public void onBackdropSource() {
        showBackdropSources();
      }

      @Override
      public void onChooseBackdropImage() {
        chooseBackdropImage();
      }
    });

    binding.recyclerView.setLayoutManager(new LinearLayoutManager(this));
    binding.recyclerView.setAdapter(adapter);

    // Leaving a screen supersedes a pending generate request, like the iOS sample.
    binding.toolbar.setNavigationOnClickListener(v -> {
      cancelPendingRequest();
      MainViewModel.Screen parent = parentOf(viewModel.getCurrentScreen());
      if (parent != null) {
        viewModel.navigateTo(parent);
      }
    });

    binding.toolbar.setOnMenuItemClickListener(item -> {
      int id = item.getItemId();
      if (id == R.id.action_save_payload) {
        viewModel.savePayload();
        android.widget.Toast.makeText(this, R.string.payload_saved,
            android.widget.Toast.LENGTH_SHORT).show();
        return true;
      } else if (id == R.id.action_reset_payload) {
        viewModel.resetPayloadToDefault();
        return true;
      } else if (id == R.id.action_import_export) {
        showImportExportDialog();
        return true;
      } else if (id == R.id.action_add_instance) {
        showAddApiKeyDialog();
        return true;
      }
      return false;
    });

    shopInventory = new ShopInventory(this);
    shopView = new ShopView(this, shopInventory, new ShopView.Listener() {
      @Override
      public void onBuy(ShopCatalog.Product product) {
        withNotificationPermission(() -> startShopPurchase(product));
      }

      @Override
      public void onToggleOrientation() {
        shopInventory.setLandscape(!shopInventory.landscape());
        shopView.refresh();
        applyOrientationLock();
      }

      @Override
      public void onOpenSettings() {
        activeDialog = ShopDialogs.showSettings(MainActivity.this, shopInventory, () -> { });
      }
    });
    shopView.setVisibility(View.GONE);
    // Above the list and app bar, below the callback chips and the bottom navigation.
    binding.getRoot().addView(shopView,
        binding.getRoot().indexOfChild(binding.callbackChipContainer),
        new CoordinatorLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
    binding.bottomNav.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
      CoordinatorLayout.LayoutParams params =
          (CoordinatorLayout.LayoutParams) shopView.getLayoutParams();
      if (params.bottomMargin != b - t) {
        params.bottomMargin = b - t;
        shopView.setLayoutParams(params);
      }
    });

    binding.bottomNav.setOnItemSelectedListener(item -> {
      cancelPendingRequest();
      int id = item.getItemId();
      showShop(id == R.id.tab_shop);
      if (id == R.id.tab_shop) {
        return true;
      } else if (id == R.id.tab_test) {
        viewModel.navigateTo(MainViewModel.Screen.TEST);
      } else if (id == R.id.tab_settings) {
        viewModel.navigateTo(MainViewModel.Screen.SETTINGS);
      } else if (id == R.id.tab_api) {
        viewModel.navigateTo(MainViewModel.Screen.API);
      }
      return true;
    });

    // Enabled only on sub-screens (see updateToolbarForScreen); top-level Back stays with the
    // system, which moves the task back on Android 12+ and keeps this instance alive.
    backToParent = new OnBackPressedCallback(false) {
      @Override
      public void handleOnBackPressed() {
        cancelPendingRequest();
        MainViewModel.Screen parent = parentOf(viewModel.getCurrentScreen());
        if (parent != null) {
          viewModel.navigateTo(parent);
        }
      }
    };
    getOnBackPressedDispatcher().addCallback(this, backToParent);

    viewModel.getItems().observe(this, items -> {
      if (items != null) {
        adapter.submitList(items);
      }
      updateToolbarForScreen();
    });
    applyOrientationLock();

    StashNative stashPayCard = StashNative.getInstance();
    StashNative.KeepAliveConfig keepAliveConfig = new StashNative.KeepAliveConfig();
    keepAliveConfig.notificationTitle = "Stash sample";
    keepAliveConfig.notificationText = "Tap to return after paying in the browser";
    stashPayCard.setKeepAliveConfig(keepAliveConfig);
    syncKeepAlive();
    sdkListener = new StashNative.StashNativeListener() {
      @Override
      public void onQrCodeScanned(String content) {
        Log.i(TAG, "QR code scanned");
        runOnUiThread(() -> addCallbackChip("QR Scanned · " + content));
      }

      @Override
      public void onScannerError(StashNative.ScannerError error) {
        Log.w(TAG, "Scanner error: " + error.name());
        runOnUiThread(() -> addCallbackChip("Scanner Error · " + error.name()));
      }

      @Override
      public void onPaymentSuccess(String order) {
        Log.i(TAG, "Payment successful");
        String label = order != null && !order.isEmpty()
            ? "Payment Success · " + order
            : "Payment Success";
        runOnUiThread(() -> {
          if (!finishShopPurchase(true, null)) {
            addCallbackChip(label);
          }
        });
      }

      @Override
      public void onPaymentFailure() {
        Log.i(TAG, "Payment failed");
        runOnUiThread(() -> {
          if (!finishShopPurchase(false, null)) {
            addCallbackChip("Payment Failure");
          }
        });
      }

      @Override
      public void onCardDismissed() {
        Log.i(TAG, "Card dismissed");
        runOnUiThread(() -> {
          shopPending = null;
          addCallbackChip("Card Dismissed");
        });
      }

      @Override
      public void onScannerDismissed() {
        Log.i(TAG, "Scanner dismissed");
        runOnUiThread(() -> addCallbackChip("Scanner Dismissed"));
      }

      @Override
      public void onPageLoaded(long loadTimeMs) {
        Log.i(TAG, "Page loaded in " + loadTimeMs + "ms");
        runOnUiThread(() -> addCallbackChip("Page Loaded · " + loadTimeMs + " ms"));
      }

      @Override
      public void onNetworkError() {
        Log.e(TAG, "Network error");
        runOnUiThread(() -> {
          if (!finishShopPurchase(false, getString(R.string.shop_failed_network))) {
            addCallbackChip("Network Error");
          }
        });
      }

      @Override
      public void onExternalPayment(String url) {
        Log.i(TAG, "External payment requested");
        runOnUiThread(() -> addCallbackChip("External Payment"));
      }

      @Override
      public void onBrowserDismissed() {
        Log.i(TAG, "Browser dismissed");
        runOnUiThread(() -> {
          shopPending = null;
          addCallbackChip("Browser Dismissed");
        });
      }

    };
    stashPayCard.setListener(sdkListener);
    current = new WeakReference<>(this);

    // Handle a stashdemo:// deeplink that cold-started the app. Recreations (config change,
    // process-death restore) redeliver the same intent; do not re-fire the outcome dialog.
    if (savedInstanceState == null) {
      handleDeepLink(getIntent());
      handleDebugLaunch(getIntent());
    }
  }

  @Override
  protected void onNewIntent(Intent intent) {
    super.onNewIntent(intent);
    // DeepLinkActivity's clear-top return lands here while the app is already running.
    setIntent(intent);
    handleDeepLink(intent);
    handleDebugLaunch(intent);
  }

  /** Debug sample launch hook for repeatable device checks. */
  private void handleDebugLaunch(Intent intent) {
    if (!BuildConfig.DEBUG || intent == null) {
      return;
    }
    String checkoutUrl = intent.getStringExtra("stash-url");
    if (checkoutUrl == null || checkoutUrl.trim().isEmpty()) {
      return;
    }
    intent.removeExtra("stash-url");
    binding.getRoot().post(() -> {
      if (isFinishing() || isDestroyed()) {
        return;
      }
      presentCard(checkoutUrl);
    });
  }

  /** Shows a deeplink on the live instance without relaunching it; dropped if there is none. */
  static void deliverDeepLink(String url) {
    MainActivity activity = current.get();
    if (activity != null && !activity.isFinishing() && !activity.isDestroyed()) {
      activity.showDeepLink(url);
    }
  }

  private void handleDeepLink(Intent intent) {
    String url = intent != null ? intent.getStringExtra(EXTRA_DEEP_LINK) : null;
    if (url != null) {
      showDeepLink(url);
    }
  }

  // Shows stashdemo:// deeplinks fired from the test card to simulate a payment redirect.
  private void showDeepLink(String url) {
    Log.i(TAG, "Deeplink received");
    // Browser checkout returns its result through the deeplink.
    if (url.contains("stash-pay/success") && finishShopPurchase(true, null)) {
      return;
    } else if (url.contains("stash-pay/failure") && finishShopPurchase(false, null)) {
      return;
    }
    if (url.contains("stash-pay/success")) {
      addCallbackChip("Deeplink · Payment Success");
    } else if (url.contains("stash-pay/failure")) {
      addCallbackChip("Deeplink · Payment Failure");
    } else if (url.contains("stash-pay/cancel")) {
      addCallbackChip("Deeplink · Cancel");
    } else {
      addCallbackChip("Deeplink · " + url);
    }
  }

  private void syncKeepAlive() {
    StashNative.getInstance().setKeepAliveEnabled(viewModel.isKeepAliveEnabled());
  }

  private void showOutcomeDialog(String title, String message) {
    // Network completions can land after the activity is gone; showing a dialog then
    // throws BadTokenException.
    if (isFinishing() || isDestroyed()) {
      return;
    }
    activeDialog = new AlertDialog.Builder(this)
        .setTitle(title)
        .setMessage(message)
        .setPositiveButton(android.R.string.ok, null)
        .show();
  }

  /**
   * The dialog on screen, if any. Only orientation is in configChanges, so a dark-mode or
   * font-scale change recreates this activity and would otherwise leak the dialog window.
   */
  private android.app.Dialog activeDialog;

  /** Safety cap; chips also auto-expire after a few seconds. */
  private static final int MAX_CALLBACK_CHIPS = 6;
  private static final long CALLBACK_CHIP_LIFETIME_MS = 5000L;
  private final java.text.SimpleDateFormat callbackTimeFormat =
      new java.text.SimpleDateFormat("HH:mm:ss", java.util.Locale.US);

  /**
   * Every SDK callback (and deeplink outcome) is surfaced the same way: a full-width row with a
   * timestamp. Tap to dismiss, or let it expire.
   */
  private void addCallbackChip(String label) {
    // The Shop reports results in its own dialogs; chips belong to the test screens.
    if (binding == null || shopVisible) {
      return;
    }
    final LinearLayout container = binding.callbackChipContainer;

    LinearLayout row = new LinearLayout(this);
    row.setOrientation(LinearLayout.HORIZONTAL);
    row.setGravity(Gravity.CENTER_VERTICAL);
    row.setBackgroundResource(R.drawable.bg_callback_chip);
    row.setPadding(dp(16), dp(11), dp(16), dp(11));
    row.setElevation(dp(3));

    TextView text = new TextView(this);
    text.setText(label);
    text.setTextColor(ContextCompat.getColor(this, R.color.on_primary));
    text.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f);
    text.setMaxLines(1);
    text.setEllipsize(TextUtils.TruncateAt.END);
    LinearLayout.LayoutParams textLp = new LinearLayout.LayoutParams(
        0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
    text.setLayoutParams(textLp);

    TextView time = new TextView(this);
    time.setText(callbackTimeFormat.format(new java.util.Date()));
    time.setTextColor(ContextCompat.getColor(this, R.color.callback_chip_time));
    time.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f);
    LinearLayout.LayoutParams timeLp = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    timeLp.leftMargin = dp(8);
    time.setLayoutParams(timeLp);

    row.addView(text);
    row.addView(time);

    LinearLayout.LayoutParams rowLp = new LinearLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    rowLp.topMargin = dp(8);
    row.setLayoutParams(rowLp);
    row.setOnClickListener(v -> removeCallbackChip(container, v));

    // Newest on top; the stack grows downward and oldest falls off the bottom.
    container.addView(row, 0);
    while (container.getChildCount() > MAX_CALLBACK_CHIPS) {
      container.removeViewAt(container.getChildCount() - 1);
    }

    row.setAlpha(0f);
    row.setTranslationY(-dp(8));
    row.animate().alpha(1f).translationY(0f).setDuration(200).start();

    // Chips expire, so speak each one as it arrives for TalkBack users.
    container.announceForAccessibility(label);

    final View expiring = row;
    row.postDelayed(() -> removeCallbackChip(container, expiring), CALLBACK_CHIP_LIFETIME_MS);
  }

  private void removeCallbackChip(LinearLayout container, View chip) {
    if (chip.getParent() != container) {
      return;
    }
    chip.animate().alpha(0f).translationY(dp(8)).setDuration(200)
        .withEndAction(() -> {
          if (chip.getParent() == container) {
            container.removeView(chip);
          }
        }).start();
  }

  private int dp(int value) {
    return Math.round(value * getResources().getDisplayMetrics().density);
  }

  /** Parent screen for back navigation; null for top-level tabs. */
  private MainViewModel.Screen parentOf(MainViewModel.Screen screen) {
    switch (screen) {
      case CHECKOUT_PAYLOAD:
      case WEBSHOP_PAYLOAD:
        return MainViewModel.Screen.INSTANCE_DETAILS;
      case INSTANCE_DETAILS:
        return MainViewModel.Screen.API;
      case CARD_OPTIONS:
      case BROWSER_OPTIONS:
      case SCANNER_OPTIONS:
        return MainViewModel.Screen.SETTINGS;
      default:
        return null;
    }
  }

  /** Each tab titles the toolbar with its own name; Test keeps the app title. Drill-in sub-screens
   * show a back arrow + their title and keep the bottom-nav highlight in sync: presentation options
   * stay under Settings; instance details and the payload editors stay under Instances. */
  private void updateToolbarForScreen() {
    if (binding == null) {
      return;
    }
    // Test shows the Stash wordmark logo; every other screen uses a text title.
    if (shopVisible) {
      // The Shop has no sub-screens; Back stays with the system.
      backToParent.setEnabled(false);
      return;
    }
    MainViewModel.Screen screen = viewModel.getCurrentScreen();
    backToParent.setEnabled(parentOf(screen) != null);
    boolean isTest = screen == MainViewModel.Screen.TEST;
    binding.toolbarLogo.setVisibility(isTest ? View.VISIBLE : View.GONE);
    // Save/Reset live in the app bar, and only on the payload editors.
    boolean isPayload = screen == MainViewModel.Screen.CHECKOUT_PAYLOAD
        || screen == MainViewModel.Screen.WEBSHOP_PAYLOAD;
    binding.toolbar.getMenu().clear();
    if (isPayload) {
      binding.toolbar.inflateMenu(R.menu.payload_editor);
    } else if (screen == MainViewModel.Screen.API) {
      binding.toolbar.inflateMenu(R.menu.instances);
    }
    switch (screen) {
      case INSTANCE_DETAILS:
        binding.toolbar.setTitle(R.string.nav_instance_details);
        binding.toolbar.setNavigationIcon(R.drawable.ic_arrow_back_24);
        binding.bottomNav.getMenu().findItem(R.id.tab_api).setChecked(true);
        break;
      case CHECKOUT_PAYLOAD:
        binding.toolbar.setTitle(R.string.nav_checkout_payload);
        binding.toolbar.setNavigationIcon(R.drawable.ic_arrow_back_24);
        binding.bottomNav.getMenu().findItem(R.id.tab_api).setChecked(true);
        break;
      case WEBSHOP_PAYLOAD:
        binding.toolbar.setTitle(R.string.nav_webshop_payload);
        binding.toolbar.setNavigationIcon(R.drawable.ic_arrow_back_24);
        binding.bottomNav.getMenu().findItem(R.id.tab_api).setChecked(true);
        break;
      case CARD_OPTIONS:
      case BROWSER_OPTIONS:
      case SCANNER_OPTIONS:
        int optionsTitle = R.string.nav_card_options;
        if (screen == MainViewModel.Screen.BROWSER_OPTIONS) {
          optionsTitle = R.string.nav_browser_options;
        } else if (screen == MainViewModel.Screen.SCANNER_OPTIONS) {
          optionsTitle = R.string.nav_code_link_options;
        }
        binding.toolbar.setTitle(optionsTitle);
        binding.toolbar.setNavigationIcon(R.drawable.ic_arrow_back_24);
        binding.bottomNav.getMenu().findItem(R.id.tab_settings).setChecked(true);
        break;
      case SETTINGS:
        binding.toolbar.setTitle(R.string.tab_settings);
        binding.toolbar.setNavigationIcon(null);
        binding.bottomNav.getMenu().findItem(R.id.tab_settings).setChecked(true);
        break;
      case API:
        binding.toolbar.setTitle(R.string.tab_api);
        binding.toolbar.setNavigationIcon(null);
        binding.bottomNav.getMenu().findItem(R.id.tab_api).setChecked(true);
        break;
      case TEST:
      default:
        binding.toolbar.setTitle("");
        binding.toolbar.setNavigationIcon(null);
        binding.bottomNav.getMenu().findItem(R.id.tab_test).setChecked(true);
    }
  }

  private void applyOrientationLock() {
    if (shopVisible) {
      // The Shop locks to portrait or landscape like a game; the toggle sits in its top bar.
      setRequestedOrientation(shopInventory.landscape()
          ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
          : ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT);
      return;
    }
    setRequestedOrientation(viewModel.isLockLandscape()
        ? ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
        : ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED);
  }

  /**
   * One text area serves both directions: it opens holding the exported document (copy it out),
   * and Import reads back whatever is in it. The format is shared with the iOS sample.
   */
  private void showImportExportDialog() {
    if (isFinishing() || isDestroyed()) {
      return;
    }
    // Full-screen so a long document is comfortable to edit, matching the iOS sheet.
    android.app.Dialog dialog =
        new android.app.Dialog(this, R.style.Theme_StashNativeDemo_FullScreenDialog);
    dialog.setContentView(R.layout.dialog_import_export);
    android.widget.EditText field = dialog.findViewById(R.id.importExportText);
    field.setText(viewModel.exportInstancesJson());

    com.google.android.material.appbar.MaterialToolbar toolbar =
        dialog.findViewById(R.id.importExportToolbar);
    toolbar.setNavigationOnClickListener(v -> dialog.dismiss());
    toolbar.inflateMenu(R.menu.import_export);
    toolbar.setOnMenuItemClickListener(item -> {
      int id = item.getItemId();
      if (id == R.id.action_copy_instances) {
        android.content.ClipboardManager clipboard =
            (android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
        if (clipboard != null) {
          android.content.ClipData clip = android.content.ClipData.newPlainText(
              "Stash instances", field.getText().toString());
          if (android.os.Build.VERSION.SDK_INT >= 33) {
            // The document holds plaintext secrets; keep them out of the clipboard preview.
            android.os.PersistableBundle extras = new android.os.PersistableBundle();
            extras.putBoolean(android.content.ClipDescription.EXTRA_IS_SENSITIVE, true);
            clip.getDescription().setExtras(extras);
          }
          clipboard.setPrimaryClip(clip);
          android.widget.Toast.makeText(
              this, R.string.import_export_copied, android.widget.Toast.LENGTH_SHORT).show();
        }
        return true;
      } else if (id == R.id.action_import_instances) {
        int added = viewModel.importInstancesJson(field.getText().toString());
        String message;
        if (added < 0) {
          message = getString(R.string.import_export_invalid);
        } else if (added == 0) {
          message = getString(R.string.import_export_none);
        } else {
          message = getString(R.string.import_export_added, added);
        }
        android.widget.Toast.makeText(this, message, android.widget.Toast.LENGTH_SHORT).show();
        if (added > 0) {
          dialog.dismiss();
        }
        return true;
      }
      return false;
    });
    dialog.show();
    activeDialog = dialog;
  }

  private void confirmDeleteInstance() {
    if (isFinishing() || isDestroyed()) {
      return;
    }
    activeDialog = new AlertDialog.Builder(this)
        .setTitle(R.string.delete_instance_title)
        .setPositiveButton(R.string.delete_instance_confirm,
            (dialog, which) -> viewModel.deleteEditingInstance())
        .setNegativeButton(android.R.string.cancel, null)
        .show();
  }

  private void showAddApiKeyDialog() {
    if (isFinishing() || isDestroyed()) {
      return;
    }
    View content = getLayoutInflater().inflate(R.layout.dialog_add_api_key, null);
    android.widget.EditText nameField = content.findViewById(R.id.addKeyName);
    android.widget.EditText appIdField = content.findViewById(R.id.addKeyAppId);
    android.widget.EditText valueField = content.findViewById(R.id.addKeyValue);
    com.google.android.material.materialswitch.MaterialSwitch prodSwitch =
        content.findViewById(R.id.addKeyProduction);
    activeDialog = new AlertDialog.Builder(this)
        .setTitle(R.string.add_api_key_title)
        .setView(content)
        .setPositiveButton(android.R.string.ok, (dialog, which) -> {
          String name = nameField.getText() != null ? nameField.getText().toString() : "";
          String appId = appIdField.getText() != null ? appIdField.getText().toString() : "";
          String key = valueField.getText() != null ? valueField.getText().toString() : "";
          if (!MainViewModel.trimSecret(key).isEmpty() && !MainViewModel.isValidBase64(key)) {
            android.widget.Toast.makeText(this, R.string.error_secret_base64,
                android.widget.Toast.LENGTH_SHORT).show();
          } else if (!viewModel.addApiKey(name, appId, key, prodSwitch.isChecked())) {
            android.widget.Toast.makeText(this, R.string.add_api_key_incomplete,
                android.widget.Toast.LENGTH_SHORT).show();
          }
        })
        .setNegativeButton(android.R.string.cancel, null)
        .show();
  }

  private void showBackdropSources() {
    MainViewModel.BackdropSource[] sources = MainViewModel.BackdropSource.values();
    CharSequence[] labels = new CharSequence[sources.length];
    for (int i = 0; i < sources.length; i++) {
      labels[i] = getString(sources[i].labelRes);
    }
    activeDialog = new AlertDialog.Builder(this)
        .setTitle(R.string.option_backdrop_source)
        .setSingleChoiceItems(labels, viewModel.getBackdropSource().ordinal(), (dialog, which) -> {
          dialog.dismiss();
          cancelBackdropLoad();
          MainViewModel.BackdropSource source = sources[which];
          if (source == MainViewModel.BackdropSource.IMAGE
              && viewModel.getBackdropImage() == null) {
            chooseBackdropImage();
          } else {
            viewModel.setBackdropSource(source);
          }
        })
        .setNegativeButton(android.R.string.cancel, null)
        .show();
  }

  private void chooseBackdropImage() {
    cancelBackdropLoad();
    try {
      backdropPicker.launch(new String[] {"image/*"});
    } catch (ActivityNotFoundException expected) {
      android.widget.Toast.makeText(this, R.string.error_image_picker,
          android.widget.Toast.LENGTH_LONG).show();
    }
  }

  private void loadBackdropImage(Uri uri) {
    cancelBackdropLoad();
    final int generation = backdropLoadGeneration;
    pendingBackdropLoad = backdropExecutor.submit(() -> {
      SampleBackdropImage image = SampleBackdropImage.load(getContentResolver(), uri);
      runOnUiThread(() -> {
        if (destroyed || isFinishing() || generation != backdropLoadGeneration) {
          if (image != null) {
            image.recycle();
          }
          return;
        }
        pendingBackdropLoad = null;
        if (image != null) {
          viewModel.setBackdropImage(image);
        } else {
          android.widget.Toast.makeText(this, R.string.error_backdrop_image,
              android.widget.Toast.LENGTH_LONG).show();
        }
      });
    });
  }

  private void cancelBackdropLoad() {
    backdropLoadGeneration++;
    if (pendingBackdropLoad != null) {
      pendingBackdropLoad.cancel(true);
      pendingBackdropLoad = null;
    }
  }

  private void openCard() {
    cancelPendingRequest();
    String url = viewModel.getCheckoutUrl();
    if (url == null || url.trim().isEmpty()) {
      showOutcomeDialog("Error", getString(R.string.error_checkout_url));
      return;
    }
    presentCard(url.trim());
  }

  private void presentCard(String url) {
    if (isFinishing() || isDestroyed()) {
      return;
    }
    cardOpenRequests++;
    StashNative sdk = StashNative.getInstance();
    StashNative.CardConfig config = viewModel.getCardConfig();
    if (!sdk.isCurrentlyPresented()) {
      Bitmap backdrop = null;
      MainViewModel.BackdropSource source = viewModel.getBackdropSource();
      if (config.orientationPreference == StashNative.CardConfig.ORIENTATION_PORTRAIT
          && source != MainViewModel.BackdropSource.NONE) {
        if (source == MainViewModel.BackdropSource.SCREENSHOT) {
          backdrop = SampleBackdropCapture.capture(getWindow().getDecorView());
        } else if (viewModel.getBackdropImage() != null) {
          backdrop = viewModel.getBackdropImage().copy();
        }
        if (backdrop == null) {
          android.widget.Toast.makeText(this, R.string.error_backdrop_prepare,
              android.widget.Toast.LENGTH_LONG).show();
          return;
        }
      }
      // The SDK owns this bitmap; the selected custom image stays with the ViewModel.
      StashNative.setBackdropBitmap(backdrop);
    }
    Log.i(TAG, "Opening card");
    sdk.openCard(this, url, config);
  }

  private void openBrowser() {
    cancelPendingRequest();
    String url = viewModel.getBrowserUrl();
    if (url == null || url.trim().isEmpty()) {
      showOutcomeDialog("Error", getString(R.string.error_browser_url));
      return;
    }
    StashNative.getInstance().openBrowser(MainActivity.this, url.trim());
  }

  /**
   * Keep-alive shows a notification, which needs POST_NOTIFICATIONS on Android 13+. Cards start it
   * for external payments and the browser for every open, so ask once before the first of either,
   * then continue with the open whether or not it is granted.
   */
  private void withNotificationPermission(Runnable action) {
    if (Build.VERSION.SDK_INT < 33
        || !viewModel.isKeepAliveEnabled()
        || notificationPermissionRequested
        || ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS)
            == PackageManager.PERMISSION_GRANTED) {
      action.run();
      return;
    }
    // The open supersedes a pending request even while the prompt is up.
    cancelPendingRequest();
    notificationPermissionRequested = true;
    afterNotificationPermission = action;
    notificationPermission.launch(Manifest.permission.POST_NOTIFICATIONS);
  }

  /** Supersedes the pending generate request; its completion can no longer reach the UI. */
  private void cancelPendingRequest() {
    requestGeneration++;
    if (shopRequestInFlight) {
      shopRequestInFlight = false;
      if (shopView != null) {
        shopView.setBusy(null);
      }
    }
    if (pendingRequest != null) {
      pendingRequest.cancel(true);
      pendingRequest = null;
    }
    HttpURLConnection connection = activeConnection;
    if (connection != null) {
      connection.disconnect();
    }
  }

  private void generateCheckout() {
    generateAndOpen(CHECKOUT_PATH, viewModel.getActiveCheckoutPayload(), false,
        R.string.error_generate_checkout_url, "checkout URL");
  }

  private void generateCheckoutForBrowser() {
    generateAndOpen(CHECKOUT_PATH, viewModel.getActiveCheckoutPayload(), true,
        R.string.error_generate_checkout_url, "checkout URL");
  }

  private void openWebshopForBrowser() {
    generateAndOpen(WEBSHOP_PATH, viewModel.getActiveWebshopPayload(), true,
        R.string.error_generate_webshop_url, "authenticated webshop URL");
  }

  /** Where a generate request reports; both run on the main thread for the latest request. */
  private interface GenerateCallback {
    void onUrl(String url);

    void onError(String message);
  }

  /**
   * Signs the saved payload, POSTs it, and opens the returned URL in the card or the browser.
   * The body is whatever the user saved in Settings; it is signed and sent byte for byte.
   */
  private void generateAndOpen(String path, final String payload, final boolean openInBrowser,
      final int errorRes, final String label) {
    cancelPendingRequest();
    generate(path, payload, errorRes, label, new GenerateCallback() {
      @Override
      public void onUrl(String url) {
        if (openInBrowser) {
          Log.i(TAG, "Opening browser");
          StashNative.getInstance().openBrowser(MainActivity.this, url);
        } else {
          presentCard(url);
        }
      }

      @Override
      public void onError(String message) {
        showOutcomeDialog("Error", message);
      }
    });
  }

  /**
   * Signs the payload with the selected instance, POSTs it, and reports the returned URL. Call
   * {@link #cancelPendingRequest()} first so this becomes the only request that may report.
   */
  private void generate(String path, final String payload, final int errorRes, final String label,
      final GenerateCallback callback) {
    final String urlString = viewModel.getApiBaseUrl() + path;
    final String appId = viewModel.getActiveAppId();
    final String ingressSecret = viewModel.getActiveApiKey();
    // The selected instance signs or nothing does; never substitute the bundled credential.
    if (appId.isEmpty() || ingressSecret.isEmpty()) {
      callback.onError(getString(R.string.add_api_key_incomplete));
      return;
    }
    if (!MainViewModel.isValidBase64(ingressSecret)) {
      callback.onError(getString(R.string.error_secret_base64));
      return;
    }

    final int generation = requestGeneration;
    pendingRequest = networkExecutor.submit(() -> {
      // Sign the exact bytes that go on the wire, then send them unchanged.
      byte[] bytes = payload.getBytes(StandardCharsets.UTF_8);
      final String signature;
      try {
        signature = StashHmac.signature(appId, ingressSecret, bytes);
      } catch (Exception e) {
        // A secret that does not decode or a missing MAC is a configuration error, not a
        // network failure; say so instead of showing the generic generation dialog.
        Log.e(TAG, "Signing " + label + " request failed");
        runOnUiThread(() -> {
          if (!destroyed && !isFinishing() && generation == requestGeneration) {
            callback.onError(getString(R.string.error_sign_request));
          }
        });
        return;
      }
      HttpURLConnection conn = null;
      try {
        URL url = new URL(urlString);
        conn = (HttpURLConnection) url.openConnection();
        activeConnection = conn;
        if (destroyed || generation != requestGeneration
            || Thread.currentThread().isInterrupted()) {
          return;
        }
        conn.setRequestMethod("POST");
        conn.setRequestProperty("Content-Type", "application/json");
        conn.setRequestProperty("x-stash-hmac-signature", signature);
        conn.setDoOutput(true);
        conn.setConnectTimeout(NETWORK_TIMEOUT_MS);
        conn.setReadTimeout(NETWORK_TIMEOUT_MS);
        conn.setFixedLengthStreamingMode(bytes.length);
        try (OutputStream os = conn.getOutputStream()) {
          os.write(bytes);
        }

        int code = conn.getResponseCode();
        if (code >= 200 && code < 300) {
          java.util.Scanner scanner = new java.util.Scanner(
              conn.getInputStream(), StandardCharsets.UTF_8.name()).useDelimiter("\\A");
          String response = scanner.hasNext() ? scanner.next() : "";
          scanner.close();
          JSONObject json = new JSONObject(response);
          // org.json coerces an explicit JSON null to the string "null"; isNull covers both.
          String generated = json.isNull("url") ? null : json.optString("url");
          if (generated != null) {
            final String finalUrl = generated.trim();
            // Re-check after trim: a whitespace-only url passes a pre-trim isEmpty guard.
            if (!finalUrl.isEmpty()) {
              runOnUiThread(() -> {
                if (destroyed || isFinishing() || generation != requestGeneration) {
                  return;
                }
                acceptedCompletions++;
                callback.onUrl(finalUrl);
              });
              return;
            }
          }
        }
      } catch (Exception e) {
        Log.e(TAG, "Generate " + label + " failed");
      } finally {
        if (conn != null) {
          conn.disconnect();
          if (activeConnection == conn) {
            activeConnection = null;
          }
        }
      }
      runOnUiThread(() -> {
        if (!destroyed && !isFinishing() && generation == requestGeneration) {
          callback.onError(getString(errorRes));
        }
      });
    });
  }

  // ---- Shop tab -------------------------------------------------------------------------------

  /** Shows or hides the Shop over the test screens; the bottom navigation stays. */
  private void showShop(boolean show) {
    if (shopVisible == show || binding == null) {
      return;
    }
    shopVisible = show;
    shopView.setVisibility(show ? View.VISIBLE : View.GONE);
    binding.appBarLayout.setVisibility(show ? View.GONE : View.VISIBLE);
    binding.recyclerView.setVisibility(show ? View.GONE : View.VISIBLE);
    if (show) {
      shopView.refresh();
      binding.callbackChipContainer.removeAllViews();
    }
    applyOrientationLock();
    updateToolbarForScreen();
    ViewCompat.requestApplyInsets(binding.getRoot());
  }

  /** Creates a checkout link for the product and opens it in the card or the browser. */
  private void startShopPurchase(ShopCatalog.Product product) {
    if (!shopVisible || shopRequestInFlight || StashNative.getInstance().isCurrentlyPresented()) {
      return;
    }
    final boolean browser = shopInventory.browserCheckout();
    final String payload = ShopCatalog.checkoutPayload(product, shopInventory.linkTestMode());
    cancelPendingRequest();
    shopRequestInFlight = true;
    shopView.setBusy(product.id);
    generate(CHECKOUT_PATH, payload, R.string.shop_failed_link, "shop checkout URL",
        new GenerateCallback() {
          @Override
          public void onUrl(String url) {
            shopRequestInFlight = false;
            shopView.setBusy(null);
            shopPending = product;
            if (browser) {
              StashNative.getInstance().openBrowser(MainActivity.this, url);
            } else {
              presentShopCard(url);
            }
          }

          @Override
          public void onError(String message) {
            shopRequestInFlight = false;
            shopView.setBusy(null);
            shopPending = null;
            activeDialog = ShopDialogs.showResult(MainActivity.this, false, product, null,
                message);
          }
        });
  }

  /**
   * Opens the card in portrait. When the shop is locked to landscape the SDK shows the card in
   * its own portrait screen over a capture of the shop, and the game keeps its orientation.
   */
  private void presentShopCard(String url) {
    if (isFinishing() || isDestroyed()) {
      return;
    }
    StashNative.CardConfig config = new StashNative.CardConfig();
    config.orientationPreference = StashNative.CardConfig.ORIENTATION_PORTRAIT;
    StashNative.setBackdropBitmap(shopInventory.landscape()
        ? SampleBackdropCapture.capture(getWindow().getDecorView())
        : null);
    StashNative.getInstance().openCard(this, url, config);
  }

  /**
   * Shows the result of the pending shop purchase, granting its items on success. Returns false
   * when no shop purchase is waiting, so the event goes to the test screens instead.
   */
  private boolean finishShopPurchase(boolean success, String message) {
    ShopCatalog.Product product = shopPending;
    if (product == null || binding == null) {
      return false;
    }
    shopPending = null;
    java.util.List<ShopCatalog.Grant> grants = success ? shopInventory.grant(product) : null;
    shopView.refresh();
    if (activeDialog != null && activeDialog.isShowing()) {
      activeDialog.dismiss();
    }
    activeDialog = ShopDialogs.showResult(this, success, product, grants, message);
    return true;
  }

  @Override
  protected void onRestoreInstanceState(Bundle savedInstanceState) {
    super.onRestoreInstanceState(savedInstanceState);
    // The bottom navigation restores its selection without calling the listener.
    if (binding != null && binding.bottomNav.getSelectedItemId() == R.id.tab_shop) {
      showShop(true);
    }
  }

  @Override
  protected void onResume() {
    super.onResume();
    syncKeepAlive();
  }

  @Override
  protected void onStop() {
    // A response that lands after the host leaves the screen must not open checkout later.
    cancelPendingRequest();
    super.onStop();
  }

  @Override
  protected void onPause() {
    // Credential edits persist on screen exit; also write them before a background kill.
    viewModel.flushPendingEdits();
    super.onPause();
  }

  @Override
  protected void onDestroy() {
    StashNative sdk = StashNative.getInstance();
    if (sdk.getListener() == sdkListener) {
      sdk.setListener(null);
    }
    if (current.get() == this) {
      current.clear();
    }
    destroyed = true;
    cancelBackdropLoad();
    backdropExecutor.shutdownNow();
    cancelPendingRequest();
    networkExecutor.shutdownNow();
    if (activeDialog != null) {
      if (activeDialog.isShowing()) {
        activeDialog.dismiss();
      }
      activeDialog = null;
    }
    binding = null;
    super.onDestroy();
  }
}
