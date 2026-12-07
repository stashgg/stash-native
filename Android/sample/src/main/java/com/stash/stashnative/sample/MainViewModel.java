package com.stash.stashnative.sample;

import android.app.Application;
import android.content.SharedPreferences;
import androidx.lifecycle.AndroidViewModel;
import androidx.lifecycle.LiveData;
import androidx.lifecycle.MutableLiveData;
import com.stash.stashnative.StashNative;
import java.util.ArrayList;
import java.util.List;
import java.util.UUID;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Holds UI state for MainActivity and builds the row list for each screen. */
public class MainViewModel extends AndroidViewModel {

  private static final String PREFS_NAME = "StashNativeSample";
  private static final String PREF_STASH_API_KEY = "StashApiKey";
  private static final String PREF_API_KEYS = "ApiKeysJson";
  private static final String PREF_SELECTED_API_KEY = "SelectedApiKeyId";

  /** Default URL for the Card section (manual open + baseline testing). */
  private static final String DEFAULT_CARD_URL = "https://test.stashpreview.com/";

  /** Default URL for the Browser section (same test card as iOS). */
  private static final String DEFAULT_BROWSER_URL = "https://test.stashpreview.com/";

  private static final String API_BASE_PROD = "https://api.stash.gg";
  private static final String API_BASE_TEST = "https://test-api.stash.gg";

  /** Demo ingress secret (base64) used as the HMAC key when no key is configured. */
  public static final String DEFAULT_STASH_API_KEY =
      "VDBsMm5zRU9weHk5RTZ6X0p2Y3hnLVhrMHVvS21QMG5wYTBJcmhHUHdWTV93Y0dDWVluV0hQd1ZYWHRiYWk2UA==";

  /** Demo app ID that pairs with the secret above; required by the signature header. */
  public static final String DEFAULT_STASH_APP_ID = "4fe1c1a4-b136-4187-82f2-61c9983eedf2";

  /** Display name of the bundled credential. */
  public static final String DEFAULT_STASH_KEY_NAME = "Howling Woods";

  /** Smallest card width or height the sample offers; matches the iOS sample's slider floor. */
  public static final int MIN_CONTENT_DIMENSION_DP = 240;

  /**
   * Zero (available height) or at least {@link #MIN_CONTENT_DIMENSION_DP}; the slider offers only
   * those, and any other value normalizes to the nearer of the two.
   */
  static int snapMaximumContentHeight(int value) {
    if (value >= MIN_CONTENT_DIMENSION_DP) {
      return value;
    }
    return value < MIN_CONTENT_DIMENSION_DP / 2 ? 0 : MIN_CONTENT_DIMENSION_DP;
  }

  /**
   * Standard base64 with complete or missing '=' padding; a 4n+1 length never decodes and a
   * complete group takes no padding. The iOS sample's StashHmac.secretData applies the same rule.
   */
  private static final java.util.regex.Pattern BASE64 = java.util.regex.Pattern.compile(
      "^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}(?:==)?|[A-Za-z0-9+/]{3}=?)?$");

  /** Secrets previously shipped as the bundled credential. */
  private static final String[] SUPERSEDED_BUNDLED_SECRETS = {
    "QtwPBppVziJPg7NAcfH1sbwkwx5DRbYJtezohJvFy4z505D8zNYOtstVVtJvNfxg"
  };

  private final SharedPreferences prefs;
  private final CredentialStore credentialStore;
  private final MutableLiveData<List<SettingsItem>> items = new MutableLiveData<>();

  /** Which list the RecyclerView currently shows: a bottom-nav tab or an options sub-screen. */
  public enum Screen {
    TEST,
    SETTINGS,
    API,
    CARD_OPTIONS,
    BROWSER_OPTIONS,
    SCANNER_OPTIONS,
    INSTANCE_DETAILS,
    CHECKOUT_PAYLOAD,
    WEBSHOP_PAYLOAD
  }

  private Screen currentScreen = Screen.TEST;

  // URLs (user-edited)
  private String checkoutUrl = DEFAULT_CARD_URL;
  private String browserUrl = DEFAULT_BROWSER_URL;

  // Lock the whole app (not just the checkout) to landscape.
  private boolean lockLandscape = false;

  // Credentials stay on this device; explicit exports contain plaintext secrets.
  private final List<ApiKeyEntry> apiKeys = new ArrayList<>();
  private String selectedApiKeyId;

  /** Instance whose details screen (and its payload editors) is currently open. */
  private String editingInstanceId;

  /** Credential edits typed on the details screen that have not been written to storage yet. */
  private boolean editingDirty;

  // Browser options
  private boolean keepAliveEnabled = true;

  // Payloads are per-instance (see ApiKeyEntry). This is the live edit buffer for whichever
  // payload screen is open; committed to the editing instance by savePayload().
  private String payloadDraft = "";

  private final StashNative.CardConfig cardConfig = new StashNative.CardConfig();
  private BackdropSource backdropSource = BackdropSource.NONE;
  private SampleBackdropImage backdropImage;
  private final StashNative.ScannerConfig scannerConfig =
      new StashNative.ScannerConfig();

  /** Restores saved instances from the credential store, or legacy prefs on first launch. */
  public MainViewModel(Application application) {
    super(application);
    prefs = application.getSharedPreferences(PREFS_NAME, Application.MODE_PRIVATE);
    credentialStore = new CredentialStore(application);
    loadApiKeys();
    refreshList();
  }

  /** Observable list of settings items for the RecyclerView. */
  public LiveData<List<SettingsItem>> getItems() {
    return items;
  }

  // ---- Request payloads -------------------------------------------------------------------
  // The editor sends whatever text the user saves, verbatim. Defaults are the test fixtures,
  // pretty-printed so they are pleasant to edit.

  /** Default body for /sdk/server/checkout_links/generate_quick_pay_url. */
  public static String defaultCheckoutPayload() {
    try {
      JSONObject user = new JSONObject();
      user.put("id", "7849fbc5-87fd-446d-8d9c-de25298f1092");
      user.put("validatedEmail", "test@stash.gg");
      user.put("displayName", "Test User");
      user.put(
          "profileImageUrl",
          "https://storage.googleapis.com/stash-demo-f9550"
              + ".firebasestorage.app/avatars/6564ced3-c163-4b0d-aa4e-c1a19e42aa65.png");
      user.put("platform", "ANDROID");
      JSONObject item = new JSONObject();
      item.put("id", "realMoneyProduct_gems_001");
      item.put("name", "Handful of Blackstone");
      item.put("pricePerItem", "1.99");
      item.put("quantity", 1);
      item.put("imageUrl", "https://static.stash.gg/stash_logo_128.png");
      JSONObject bonusItem = new JSONObject();
      bonusItem.put("id", "196492b7-78f1-4875-bfb5-ff612b46c1f9");
      bonusItem.put("name", "Bonus Item");
      bonusItem.put("imageUrl", "https://static.stash.gg/stash_logo_128.png");
      bonusItem.put("quantity", 1);
      JSONArray bonusItems = new JSONArray();
      bonusItems.put(bonusItem);
      JSONObject body = new JSONObject();
      body.put("user", user);
      body.put("item", item);
      body.put("currency", "USD");
      body.put("createPaymentIntent", true);
      body.put("transactionId", "6ef37116-e16f-43c6-ac72-8741c0bbd2b5");
      body.put("regionCode", "US");
      body.put("bonusItems", bonusItems);
      return prettyJson(body);
    } catch (JSONException e) {
      return "{}";
    }
  }

  /** org.json escapes forward slashes; undo that so URLs read normally in the editor. */
  private static String prettyJson(JSONObject body) throws JSONException {
    return body.toString(2).replace("\\/", "/");
  }

  /** Default body for /sdk/server/generate_url. */
  public static String defaultWebshopPayload() {
    try {
      JSONObject user = new JSONObject();
      user.put("id", "7849fbc5-87fd-446d-8d9c-de25298f1092");
      user.put("validatedEmail", "test@stash.gg");
      user.put("displayName", "Test User");
      user.put("platform", "ANDROID");
      JSONObject body = new JSONObject();
      body.put("user", user);
      body.put("target", "STORE");
      return prettyJson(body);
    } catch (JSONException e) {
      return "{}";
    }
  }

  /** Checkout body the active instance signs and sends, verbatim. */
  public String getActiveCheckoutPayload() {
    return activeEntry().checkoutPayload;
  }

  /** Webshop body the active instance signs and sends, verbatim. */
  public String getActiveWebshopPayload() {
    return activeEntry().webshopPayload;
  }

  /** Called on every keystroke, so it must not refresh the list. */
  public void setPayloadDraft(String text) {
    payloadDraft = text != null ? text : "";
  }

  /** Commits the draft for the open payload screen to the editing instance and persists it. */
  public void savePayload() {
    ApiKeyEntry entry = editingInstance();
    if (entry == null) {
      return;
    }
    if (currentScreen == Screen.CHECKOUT_PAYLOAD) {
      entry.checkoutPayload = payloadDraft;
      saveApiKeys();
    } else if (currentScreen == Screen.WEBSHOP_PAYLOAD) {
      entry.webshopPayload = payloadDraft;
      saveApiKeys();
    }
  }

  /** Restores the open payload screen to its default and rebinds the editor. */
  public void resetPayloadToDefault() {
    payloadDraft =
        currentScreen == Screen.WEBSHOP_PAYLOAD
            ? defaultWebshopPayload()
            : defaultCheckoutPayload();
    refreshList();
  }

  public void setCheckoutUrl(String url) {
    this.checkoutUrl = url != null ? url : "";
  }

  public void setBrowserUrl(String url) {
    this.browserUrl = url != null ? url : "";
  }

  public String getCheckoutUrl() {
    return checkoutUrl;
  }

  public String getBrowserUrl() {
    return browserUrl;
  }

  public Screen getCurrentScreen() {
    return currentScreen;
  }

  /** Switches the visible list to a bottom-nav tab or a dedicated drill-in screen. */
  public void navigateTo(Screen screen) {
    Screen next = screen != null ? screen : Screen.TEST;
    if (currentScreen == Screen.INSTANCE_DETAILS && next != Screen.INSTANCE_DETAILS) {
      flushPendingEdits();
    }
    currentScreen = next;
    // Entering a payload screen starts a fresh draft from the editing instance's saved body.
    ApiKeyEntry editing = editingInstance();
    if (currentScreen == Screen.CHECKOUT_PAYLOAD) {
      payloadDraft = editing != null ? editing.checkoutPayload : defaultCheckoutPayload();
    } else if (currentScreen == Screen.WEBSHOP_PAYLOAD) {
      payloadDraft = editing != null ? editing.webshopPayload : defaultWebshopPayload();
    }
    refreshList();
  }

  public void setLockLandscape(boolean on) {
    lockLandscape = on;
  }

  public boolean isLockLandscape() {
    return lockLandscape;
  }

  private void loadApiKeys() {
    apiKeys.clear();
    String json = credentialStore.read();
    if (json == null) {
      json = prefs.getString(PREF_API_KEYS, null);
    }
    if (json != null && !json.isEmpty()) {
      try {
        JSONArray arr = new JSONArray(json);
        for (int i = 0; i < arr.length(); i++) {
          apiKeys.add(ApiKeyEntry.fromJson(arr.getJSONObject(i)));
        }
      } catch (JSONException ignored) {
        // Recover malformed saved entries using the bundled defaults.
      }
    }
    if (apiKeys.isEmpty()) {
      // Seed with the bundled credential, migrating a previously saved single key if present.
      String legacy = prefs.getString(PREF_STASH_API_KEY, null);
      String seedKey = (legacy != null && !legacy.isEmpty()) ? legacy : DEFAULT_STASH_API_KEY;
      apiKeys.add(newInstance(DEFAULT_STASH_KEY_NAME, DEFAULT_STASH_APP_ID, seedKey, false));
    }
    // Migrate instances still holding a SUPERSEDED bundled secret up to the current demo
    // credential (name, app ID and secret have each changed at least once, and stored copies
    // survive reinstalls). Only superseded secrets migrate, so name/app ID/secret edits the user
    // makes to the current bundled instance in its details screen are preserved across launches.
    for (ApiKeyEntry entry : apiKeys) {
      if (isSupersededBundledSecret(entry.key)) {
        entry.name = DEFAULT_STASH_KEY_NAME;
        entry.appId = DEFAULT_STASH_APP_ID;
        entry.key = DEFAULT_STASH_API_KEY;
      }
      // Entries saved before per-instance payloads have none; seed them with the defaults.
      if (entry.checkoutPayload.isEmpty()) {
        entry.checkoutPayload = defaultCheckoutPayload();
      }
      if (entry.webshopPayload.isEmpty()) {
        entry.webshopPayload = defaultWebshopPayload();
      }
    }
    selectedApiKeyId = prefs.getString(PREF_SELECTED_API_KEY, null);
    if (selectedApiKeyId == null || findApiKey(selectedApiKeyId) == null) {
      selectedApiKeyId = apiKeys.get(0).id;
    }
    saveApiKeys();
  }

  /** True if the key is a superseded bundled secret that should migrate to the current one. */
  private static boolean isSupersededBundledSecret(String key) {
    for (String superseded : SUPERSEDED_BUNDLED_SECRETS) {
      if (superseded.equals(key)) {
        return true;
      }
    }
    return false;
  }

  /** Writes credential edits made on the details screen; a no-op when nothing changed. */
  public void flushPendingEdits() {
    if (editingDirty) {
      saveApiKeys();
    }
  }

  private void saveApiKeys() {
    editingDirty = false;
    try {
      JSONArray arr = new JSONArray();
      for (ApiKeyEntry e : apiKeys) {
        arr.put(e.toJson());
      }
      boolean wasSessionOnly = credentialStore.isSessionOnly();
      if (credentialStore.write(arr.toString())) {
        prefs
            .edit()
            .remove(PREF_API_KEYS)
            .remove(PREF_STASH_API_KEY)
            .putString(PREF_SELECTED_API_KEY, selectedApiKeyId)
            .apply();
      } else if (!wasSessionOnly) {
        android.widget.Toast.makeText(
                getApplication(),
                R.string.credentials_session_only,
                android.widget.Toast.LENGTH_LONG)
            .show();
      }
    } catch (JSONException ignored) {
      // Keep the in-memory entries if they cannot be serialized.
    }
  }

  public boolean credentialsAreSessionOnly() {
    return credentialStore.isSessionOnly();
  }

  private ApiKeyEntry findApiKey(String id) {
    for (ApiKeyEntry e : apiKeys) {
      if (e.id.equals(id)) {
        return e;
      }
    }
    return null;
  }

  private static String newId() {
    return UUID.randomUUID().toString();
  }

  /** A new instance carrying the current default payloads, so every instance starts editable. */
  private ApiKeyEntry newInstance(String name, String appId, String key, boolean production) {
    return new ApiKeyEntry(
        newId(), name, appId, key, production, defaultCheckoutPayload(), defaultWebshopPayload());
  }

  public ApiKeyEntry getSelectedApiKey() {
    return findApiKey(selectedApiKeyId);
  }

  /** Selects a saved instance and refreshes its settings. */
  public void selectApiKey(String id) {
    if (findApiKey(id) != null) {
      selectedApiKeyId = id;
      saveApiKeys();
      refreshList();
    }
  }

  /** Opens the details screen for one instance (name/app ID/secret/environment + payloads). */
  public void openInstanceDetails(String id) {
    editingInstanceId = id;
    navigateTo(Screen.INSTANCE_DETAILS);
  }

  /** Deletes the instance whose details are open and returns to the Instances list. */
  public void deleteEditingInstance() {
    if (editingInstanceId != null) {
      deleteApiKey(editingInstanceId);
      editingInstanceId = null;
    }
    navigateTo(Screen.API);
  }

  private ApiKeyEntry editingInstance() {
    return findApiKey(editingInstanceId);
  }

  // Keystroke edits update memory only; storage is written when the details screen is left,
  // when the ViewModel is cleared, or when the host pauses (see flushPendingEdits).

  /** Updates the name without rebinding the active text field. */
  public void setEditingName(String name) {
    ApiKeyEntry e = editingInstance();
    if (e != null) {
      e.name = name != null ? name : "";
      editingDirty = true;
    }
  }

  /** Updates the app ID without rebinding the active text field. */
  public void setEditingAppId(String appId) {
    ApiKeyEntry e = editingInstance();
    if (e != null) {
      e.appId = appId != null ? appId : "";
      editingDirty = true;
    }
  }

  /** Updates the secret without rebinding the active text field. */
  public void setEditingSecret(String secret) {
    ApiKeyEntry e = editingInstance();
    if (e != null) {
      e.key = secret != null ? secret : "";
      editingDirty = true;
    }
  }

  /** True for a trimmed secret matching {@link #BASE64}, the rule both samples share. */
  public static boolean isValidBase64(String secret) {
    if (secret == null) {
      return false;
    }
    String trimmed = trimSecret(secret);
    return !trimmed.isEmpty() && BASE64.matcher(trimmed).matches();
  }

  /**
   * Trims what the iOS sample trims from a secret (Swift's whitespacesAndNewlines), so a pasted
   * NBSP, U+200B or U+2028 is handled alike. String.trim() keeps those and strips other control
   * characters instead.
   */
  static String trimSecret(String secret) {
    int start = 0;
    int end = secret.length();
    while (start < end && isTrimmedWhitespace(secret.charAt(start))) {
      start++;
    }
    while (end > start && isTrimmedWhitespace(secret.charAt(end - 1))) {
      end--;
    }
    return secret.substring(start, end);
  }

  /**
   * Swift's whitespacesAndNewlines, listed rather than derived from Character.isSpaceChar so it
   * matches exactly (Swift also trims U+200B) whatever the device's Unicode tables.
   */
  private static boolean isTrimmedWhitespace(char c) {
    return (c >= '\t' && c <= '\r') || c == ' ' || c == 0x85 || c == 0xA0 || c == 0x1680
        || (c >= 0x2000 && c <= 0x200B) || c == 0x2028 || c == 0x2029 || c == 0x202F
        || c == 0x205F || c == 0x3000;
  }

  /** Saves the selected instance's API environment. */
  public void setEditingProduction(boolean production) {
    ApiKeyEntry e = editingInstance();
    if (e != null) {
      e.production = production;
      saveApiKeys();
    }
  }

  /** Returns false when the entry cannot sign; both app ID and secret are required. */
  public boolean addApiKey(String name, String appId, String key, boolean production) {
    String cleanAppId = appId != null ? appId.trim() : "";
    String cleanKey = key != null ? trimSecret(key) : "";
    if (cleanAppId.isEmpty() || cleanKey.isEmpty()) {
      return false;
    }
    String cleanName = (name != null && !name.trim().isEmpty()) ? name.trim() : "Untitled";
    ApiKeyEntry entry = newInstance(cleanName, cleanAppId, cleanKey, production);
    apiKeys.add(entry);
    selectedApiKeyId = entry.id;
    saveApiKeys();
    refreshList();
    return true;
  }

  /** Removes an instance, restoring a default entry when the list becomes empty. */
  public void deleteApiKey(String id) {
    ApiKeyEntry entry = findApiKey(id);
    if (entry == null) {
      return;
    }
    apiKeys.remove(entry);
    if (apiKeys.isEmpty()) {
      apiKeys.add(
          newInstance(DEFAULT_STASH_KEY_NAME, DEFAULT_STASH_APP_ID, DEFAULT_STASH_API_KEY, false));
    }
    if (id.equals(selectedApiKeyId)) {
      selectedApiKeyId = apiKeys.get(0).id;
    }
    saveApiKeys();
    refreshList();
  }

  // ---- Instance import/export -------------------------------------------------------------
  // Deliberately platform-neutral: same field names and types as the iOS sample, so instances
  // exported on either platform import on the other, per-instance payloads included. Key order
  // and colon spacing differ between the two serializers -- both importers read by name and
  // tolerate missing payload fields. Local ids are omitted; they are per-device and regenerated
  // on import.

  private static final int INSTANCES_EXPORT_VERSION = 2;

  /** Every instance as a portable JSON document. */
  public String exportInstancesJson() {
    try {
      JSONArray arr = new JSONArray();
      for (ApiKeyEntry entry : apiKeys) {
        JSONObject o = new JSONObject();
        o.put("name", entry.name);
        o.put("appId", entry.appId);
        o.put("ingressSecret", entry.key);
        o.put("production", entry.production);
        o.put("checkoutPayload", entry.checkoutPayload);
        o.put("webshopPayload", entry.webshopPayload);
        arr.put(o);
      }
      JSONObject root = new JSONObject();
      root.put("version", INSTANCES_EXPORT_VERSION);
      root.put("instances", arr);
      // Secrets are base64 and may contain '/', which org.json escapes; undo that so the
      // document matches what iOS emits.
      return root.toString(2).replace("\\/", "/");
    } catch (JSONException e) {
      return "{}";
    }
  }

  /**
   * Adds instances from an exported document, skipping any already present or with a blank
   * credential. Returns the number added, or -1 if the document could not be read or an entry's
   * appId or ingressSecret is missing or not a string; then nothing is imported. Optional fields
   * of the wrong type count as absent. The iOS sample applies the same rules.
   */
  public int importInstancesJson(String text) {
    try {
      JSONArray arr = new JSONObject(text != null ? text : "").getJSONArray("instances");
      List<ApiKeyEntry> imported = new ArrayList<>();
      for (int i = 0; i < arr.length(); i++) {
        JSONObject o = arr.getJSONObject(i);
        if (!(o.opt("appId") instanceof String) || !(o.opt("ingressSecret") instanceof String)) {
          return -1;
        }
        String appId = o.getString("appId").trim();
        String secret = trimSecret(o.getString("ingressSecret"));
        if (appId.isEmpty() || secret.isEmpty() || findByCredentials(appId, secret) != null) {
          continue;
        }
        String name = optionalString(o, "name").trim();
        String checkout = optionalString(o, "checkoutPayload");
        String webshop = optionalString(o, "webshopPayload");
        boolean duplicate = false;
        for (ApiKeyEntry entry : imported) {
          if (entry.appId.equals(appId) && entry.key.equals(secret)) {
            duplicate = true;
          }
        }
        if (duplicate) {
          continue;
        }
        imported.add(
            new ApiKeyEntry(
                newId(),
                name.isEmpty() ? "Untitled" : name,
                appId,
                secret,
                Boolean.TRUE.equals(o.opt("production")),
                checkout.isEmpty() ? defaultCheckoutPayload() : checkout,
                webshop.isEmpty() ? defaultWebshopPayload() : webshop));
      }
      int added = imported.size();
      if (added > 0) {
        apiKeys.addAll(imported);
        saveApiKeys();
        refreshList();
      }
      return added;
    } catch (JSONException e) {
      return -1;
    }
  }

  /** The field's string, or "" if it is missing or another type; optString would coerce. */
  private static String optionalString(JSONObject o, String key) {
    Object value = o.opt(key);
    return value instanceof String ? (String) value : "";
  }

  private ApiKeyEntry findByCredentials(String appId, String secret) {
    for (ApiKeyEntry entry : apiKeys) {
      if (entry.appId.equals(appId) && entry.key.equals(secret)) {
        return entry;
      }
    }
    return null;
  }

  /**
   * Credential the API calls sign with: always the selected entry, so secret, app ID and
   * environment can never be mixed across credentials. A blank app ID or secret (for example an
   * entry saved before HMAC signing) is reported at generate time, never replaced by the bundled
   * credential.
   */
  private ApiKeyEntry activeEntry() {
    ApiKeyEntry entry = getSelectedApiKey();
    return entry != null ? entry : newInstance("", "", "", false);
  }

  /** Active ingress secret used to sign requests. */
  public String getActiveApiKey() {
    return trimSecret(activeEntry().key);
  }

  /** Active app ID carried in the signature header. */
  public String getActiveAppId() {
    return activeEntry().appId.trim();
  }

  /** Stash API host for the active key's environment. */
  public String getApiBaseUrl() {
    return isActiveKeyProduction() ? API_BASE_PROD : API_BASE_TEST;
  }

  public boolean isActiveKeyProduction() {
    return activeEntry().production;
  }

  public void setKeepAliveEnabled(boolean on) {
    keepAliveEnabled = on;
  }

  public boolean isKeepAliveEnabled() {
    return keepAliveEnabled;
  }

  public StashNative.CardConfig getCardConfig() {
    return cardConfig;
  }

  enum BackdropSource {
    NONE(R.string.backdrop_none),
    SCREENSHOT(R.string.backdrop_screenshot),
    IMAGE(R.string.backdrop_custom_image);

    final int labelRes;

    BackdropSource(int labelRes) {
      this.labelRes = labelRes;
    }
  }

  BackdropSource getBackdropSource() {
    return backdropSource;
  }

  void setBackdropSource(BackdropSource source) {
    backdropSource = source;
    refreshList();
  }

  SampleBackdropImage getBackdropImage() {
    return backdropImage;
  }

  void setBackdropImage(SampleBackdropImage image) {
    if (backdropImage != null) {
      backdropImage.recycle();
    }
    backdropImage = image;
    setBackdropSource(BackdropSource.IMAGE);
  }

  @Override
  protected void onCleared() {
    flushPendingEdits();
    if (backdropImage != null) {
      backdropImage.recycle();
    }
    super.onCleared();
  }

  public StashNative.ScannerConfig getScannerConfig() {
    return scannerConfig;
  }

  /** Updates scanner copy without rebinding the active editor. */
  public void setScannerText(int title, String text) {
    if (title == R.string.code_link_header) {
      scannerConfig.headerText = text;
    } else if (title == R.string.code_link_callout_title) {
      scannerConfig.calloutTitle = text;
    } else if (title == R.string.code_link_callout_subtitle) {
      scannerConfig.calloutSubtitle = text;
    } else if (title == R.string.code_link_camera_unavailable) {
      scannerConfig.cameraUnavailableText = text;
    } else if (title == R.string.code_link_connected) {
      scannerConfig.connectedText = text;
    } else if (title == R.string.code_link_invalid_code) {
      scannerConfig.invalidCodeText = text;
    }
  }

  /** Restores the scanner's default text and callout visibility. */
  public void resetScannerConfig() {
    scannerConfig.headerText = null;
    scannerConfig.calloutTitle = null;
    scannerConfig.calloutSubtitle = null;
    scannerConfig.cameraUnavailableText = null;
    scannerConfig.connectedText = null;
    scannerConfig.invalidCodeText = null;
    scannerConfig.showCallout = true;
    refreshList();
  }

  /** Updates the checkout orientation preference. */
  public void setForcePortraitOnCheckout(boolean on) {
    cardConfig.orientationPreference =
        on
            ? StashNative.CardConfig.ORIENTATION_PORTRAIT
            : StashNative.CardConfig.ORIENTATION_FOLLOW_HOST;
    refreshList();
  }

  public void setCardAllowDismiss(boolean on) {
    cardConfig.allowDismiss = on;
    refreshList();
  }

  public void setCardAutoClose(boolean on) {
    cardConfig.autoClose = on;
    refreshList();
  }

  /** Updates the card dimension associated with a settings row. */
  public void setDimension(int title, int value) {
    if (title == R.string.preferred_content_width) {
      cardConfig.preferredContentWidth = Math.max(MIN_CONTENT_DIMENSION_DP, value);
    } else if (title == R.string.preferred_content_height) {
      cardConfig.preferredContentHeight = Math.max(MIN_CONTENT_DIMENSION_DP, value);
    } else if (title == R.string.maximum_content_height) {
      cardConfig.maximumContentHeight = snapMaximumContentHeight(value);
    } else if (title == R.string.edge_margin) {
      cardConfig.edgeMargin = value;
    }
  }

  /** Builds the list for the current screen. */
  public void refreshList() {
    switch (currentScreen) {
      case CARD_OPTIONS:
        items.setValue(buildCardOptionsList());
        return;
      case BROWSER_OPTIONS:
        items.setValue(buildBrowserOptionsList());
        return;
      case SCANNER_OPTIONS:
        items.setValue(buildScannerOptionsList());
        return;
      case INSTANCE_DETAILS:
        items.setValue(buildInstanceDetailsList());
        return;
      case CHECKOUT_PAYLOAD:
      case WEBSHOP_PAYLOAD:
        items.setValue(buildPayloadEditorList());
        return;
      case SETTINGS:
        items.setValue(buildSettingsList());
        return;
      case API:
        items.setValue(buildApiList());
        return;
      case TEST:
      default:
        items.setValue(buildTestList());
    }
  }

  /** Test tab: the card and browser presentation surfaces. */
  private List<SettingsItem> buildTestList() {
    List<SettingsItem> list = new ArrayList<>();

    // Card section (URL row carries an inline Open button)
    list.add(SettingsItem.sectionHeader(R.string.section_card, true, false));
    list.add(
        SettingsItem.urlPreference(
            R.string.hint_checkout_url, checkoutUrl, R.drawable.ic_ms_link_24, false, false));
    list.add(SettingsItem.actionPreference(R.string.generate_checkout, false, true));

    // Browser section
    list.add(SettingsItem.sectionHeader(R.string.section_browser, true, false));
    list.add(
        SettingsItem.urlPreference(
            R.string.hint_browser_url, browserUrl, R.drawable.ic_ms_link_24, false, false));
    list.add(SettingsItem.actionPreference(R.string.generate_checkout_for_browser, false, false));
    list.add(SettingsItem.actionPreference(R.string.open_webshop_for_browser, false, true));

    list.add(SettingsItem.sectionHeader(R.string.section_link_webshop, true, false));
    list.add(SettingsItem.actionPreference(R.string.scan_qr_code, false, true));

    return list;
  }

  /** Settings tab: orientation lock and navigation to presentation options. */
  private List<SettingsItem> buildSettingsList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.sectionHeader(R.string.section_presentation_options, true, false));
    list.add(SettingsItem.actionPreference(R.string.nav_card_options, false, false));
    list.add(SettingsItem.actionPreference(R.string.nav_browser_options, false, false));
    list.add(SettingsItem.actionPreference(R.string.nav_code_link_options, false, true));
    // Other
    list.add(SettingsItem.sectionHeader(R.string.section_other, true, false));
    list.add(
        SettingsItem.switchPreference(
            R.string.option_lock_landscape, 0, lockLandscape, false, true));
    // About: SDK version read straight from the library.
    list.add(SettingsItem.sectionHeader(R.string.section_about, true, false));
    list.add(
        SettingsItem.infoPreference(
            R.string.option_sdk_version, StashNative.getVersion(), false, true));
    return list;
  }

  private List<SettingsItem> buildBrowserOptionsList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.sectionHeader(R.string.section_general, true, false));
    list.add(SettingsItem.switchPreference(R.string.option_keep_alive,
        R.string.option_keep_alive_supporting, keepAliveEnabled, false, true));
    return list;
  }

  private List<SettingsItem> buildScannerOptionsList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.sectionHeader(R.string.section_code_link_header, true, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_header, scannerConfig.headerText,
        0, false, true));
    list.add(SettingsItem.sectionHeader(R.string.code_link_callout, true, false));
    list.add(SettingsItem.switchPreference(R.string.code_link_show_callout, 0,
        scannerConfig.showCallout, false, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_callout_title,
        scannerConfig.calloutTitle, 0, false, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_callout_subtitle,
        scannerConfig.calloutSubtitle, 0, false, true));
    list.add(SettingsItem.sectionHeader(R.string.code_link_status, true, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_camera_unavailable,
        scannerConfig.cameraUnavailableText, 0, false, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_connected,
        scannerConfig.connectedText, 0, false, false));
    list.add(SettingsItem.urlPreference(R.string.code_link_invalid_code,
        scannerConfig.invalidCodeText, 0, false, true));
    list.add(SettingsItem.sectionFooter(R.string.code_link_text_help));
    list.add(SettingsItem.actionPreference(R.string.code_link_reset, true, true));
    return list;
  }

  /** Instances tab: named instances, each production or test, selectable by their radio. */
  private List<SettingsItem> buildApiList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.sectionHeader(R.string.section_api_keys, true, false));
    for (int i = 0; i < apiKeys.size(); i++) {
      ApiKeyEntry entry = apiKeys.get(i);
      boolean last = i == apiKeys.size() - 1;
      list.add(
          SettingsItem.apiKey(
              entry.id,
              entry.name,
              entry.production,
              entry.id.equals(selectedApiKeyId),
              false,
              last));
    }
    return list;
  }

  /** Instance details: editable name/app ID/secret/environment, then per-instance payloads. */
  private List<SettingsItem> buildInstanceDetailsList() {
    List<SettingsItem> list = new ArrayList<>();
    ApiKeyEntry e = editingInstance();
    if (e == null) {
      return list;
    }
    list.add(SettingsItem.sectionHeader(R.string.section_instance, true, false));
    list.add(
        SettingsItem.urlPreference(
            R.string.instance_name, e.name, R.drawable.ic_ms_tune_24, false, false));
    list.add(
        SettingsItem.urlPreference(
            R.string.instance_app_id, e.appId, R.drawable.ic_ms_credit_card_24, false, false));
    list.add(
        SettingsItem.urlPreference(
            R.string.instance_secret, e.key, R.drawable.ic_ms_key_24, false, false));
    list.add(
        SettingsItem.switchPreference(R.string.instance_production, 0, e.production, false, true));
    list.add(SettingsItem.sectionHeader(R.string.section_payloads, true, false));
    list.add(SettingsItem.actionPreference(R.string.nav_checkout_payload, false, false));
    list.add(SettingsItem.actionPreference(R.string.nav_webshop_payload, false, true));
    list.add(SettingsItem.actionPreference(R.string.nav_delete_instance, true, true));
    return list;
  }

  /** Free-form JSON editor for the open payload screen. */
  private List<SettingsItem> buildPayloadEditorList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.payloadEditor(payloadDraft, true, true));
    return list;
  }

  private List<SettingsItem> buildCardOptionsList() {
    List<SettingsItem> list = new ArrayList<>();
    list.add(SettingsItem.sectionHeader(R.string.section_general, true, false));
    list.add(
        SettingsItem.switchPreference(
            R.string.option_force_portrait_on_checkout,
            R.string.option_force_portrait_on_checkout_supporting,
            cardConfig.orientationPreference == StashNative.CardConfig.ORIENTATION_PORTRAIT,
            false,
            false));
    list.add(
        SettingsItem.switchPreference(
            R.string.option_card_allow_dismiss,
            R.string.option_card_allow_dismiss_supporting,
            cardConfig.allowDismiss,
            false,
            false));
    list.add(
        SettingsItem.switchPreference(
            R.string.option_card_auto_close,
            R.string.option_card_auto_close_supporting,
            cardConfig.autoClose,
            false,
            true));
    list.add(SettingsItem.sectionHeader(R.string.section_backdrop, true, false));
    list.add(
        SettingsItem.actionPreference(R.string.option_backdrop_source,
            getApplication().getString(backdropSource.labelRes), false,
            backdropSource != BackdropSource.IMAGE));
    if (backdropSource == BackdropSource.IMAGE) {
      list.add(SettingsItem.actionPreference(R.string.option_backdrop_image,
          backdropImage != null ? backdropImage.name : "", false, true));
    }
    addDimensions(
        list,
        cardConfig.preferredContentWidth,
        cardConfig.preferredContentHeight,
        cardConfig.maximumContentHeight,
        cardConfig.edgeMargin);
    return list;
  }

  private void addDimensions(
      List<SettingsItem> list, float width, float height, float maximum, float margin) {
    list.add(SettingsItem.sectionHeader(R.string.section_responsive_size, true, false));
    list.add(
        SettingsItem.sliderPreference(
            R.string.preferred_content_width, Math.round(width), false, false));
    list.add(
        SettingsItem.sliderPreference(
            R.string.preferred_content_height, Math.round(height), false, false));
    list.add(
        SettingsItem.sliderPreference(
            R.string.maximum_content_height, Math.round(maximum), false, false));
    list.add(SettingsItem.sliderPreference(R.string.edge_margin, Math.round(margin), false, true));
    list.add(SettingsItem.sectionFooter(R.string.responsive_size_help));
  }
}
