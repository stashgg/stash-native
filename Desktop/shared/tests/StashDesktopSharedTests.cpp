// Parity vectors for the shared desktop contract. Plain asserts, no framework; the same vectors
// as the Android JUnit tests (UrlNormalizationTest, ThemeParameterTest, DeeplinkClassificationTest,
// ConfigDefaultsTest, StashBackgroundColorUtilsTest) plus the session flows the mobile
// implementations pin in StashNativeCardInternal.m / StashNativeCardPortraitActivity.java.
#include <clocale>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../../include/StashNativeDesktop.h"
#include "../StashDesktopConfig.h"
#include "../StashDesktopJson.h"
#include "../StashDesktopSession.h"
#include "../StashDesktopTheme.h"
#include "../StashDesktopUrl.h"
#include "../StashSdkScript.h"

using namespace stash::desktop;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        g_checks++;                                                                       \
        if (!(cond)) {                                                                    \
            g_failures++;                                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                    \
    do {                                                                                  \
        g_checks++;                                                                       \
        if (!((a) == (b))) {                                                              \
            g_failures++;                                                                 \
            std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);            \
        }                                                                                 \
    } while (0)

static bool near(double a, double b, double eps = 0.001) {
    return std::fabs(a - b) < eps;
}

static bool contains(const std::string &s, const char *needle) {
    return s.find(needle) != std::string::npos;
}

static int count(const std::string &s, const char *needle) {
    int n = 0;
    size_t pos = 0;
    std::string nd(needle);
    while ((pos = s.find(nd, pos)) != std::string::npos) {
        n++;
        pos += nd.size();
    }
    return n;
}

// -- URL --

static void testUrlNormalization() {
    std::string out;
    CHECK(!url::normalizeExternalPaymentUrl("", out));
    CHECK(!url::normalizeExternalPaymentUrl("   ", out));
    CHECK(!url::normalizeExternalPaymentUrl("javascript:alert(1)", out));
    CHECK(!url::normalizeExternalPaymentUrl("JAVASCRIPT:void(0)", out));
    CHECK(!url::normalizeExternalPaymentUrl("data:text/html,<h1>x</h1>", out));
    CHECK(!url::normalizeExternalPaymentUrl("file:///etc/passwd", out));
    // The authority must parse: a bad port would close the checkout for an unusable handoff.
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example:bogus/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example:70000/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[::1/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example]/x", out));
    // A malformed explicit scheme is rejected, never reinterpreted as a scheme-less host.
    CHECK(!url::normalizeExternalPaymentUrl("https:/pay.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("http:pay.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("HTTPS:/pay.example", out));
    CHECK(url::normalizeExternalPaymentUrl("pay.example/x", out));
    CHECK_EQ(out, std::string("https://pay.example/x"));
    // Any other explicit scheme is rejected; a scheme-less host with a port is prefixed.
    CHECK(!url::normalizeExternalPaymentUrl("ftp://pay.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("mailto:pay@example.com", out));
    CHECK(!url::normalizeExternalPaymentUrl("stashdemo://open", out));
    CHECK(!url::normalizeExternalPaymentUrl("about:blank", out));
    CHECK(url::normalizeExternalPaymentUrl("pay.example:8443/x", out));
    CHECK_EQ(out, std::string("https://pay.example:8443/x"));
    CHECK(url::normalizeExternalPaymentUrl("pay.example:8443", out));
    CHECK_EQ(out, std::string("https://pay.example:8443"));
    CHECK(url::normalizeExternalPaymentUrl("localhost:8080/x", out));
    CHECK_EQ(out, std::string("https://localhost:8080/x"));
    // Numeric opaque URIs are not hosts with ports.
    CHECK(!url::normalizeExternalPaymentUrl("tel:12345", out));
    // A digits-and-dots host is an IPv4 address and must be a valid one.
    CHECK(!url::normalizeExternalPaymentUrl("https://256.1.1.1/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://999.999.999.999/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://1.2.3/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://09.0.0.1/x", out));
    // A browser reads a backslash as a slash, ending the authority earlier than this validator.
    CHECK(!url::normalizeExternalPaymentUrl("https://010.0.0.1\\@pay.example", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example\\x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://010.0.0.1/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://0.0.0.0/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://10.0.0.1:8443/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("sms:12345", out));
    CHECK(!url::normalizeExternalPaymentUrl("custom:123/path", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.%ZZ/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example%/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example%4/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://pay.%41example/x", out));
    // Escapes are judged by what they decode to: a host byte and well-formed UTF-8.
    CHECK(!url::normalizeExternalPaymentUrl("https://pay%2Fexample/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay%00example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay%20example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay%FFexample/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay%C3example/x", out));
    // No IDNA here: Unicode labels are refused raw or escaped; punycode passes.
    CHECK(!url::normalizeExternalPaymentUrl("https://b%C3%BCcher.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://b\xC3\xBC" "cher.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://%E2%80%8D.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://%C2%80.example/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://xn--bcher-kva.example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.[example/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://pay.example:8443]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[zz::1]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[1]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[:::]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[1:2:3:4:5:6:7:8:9]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[1:2:3:4:5:6:7]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[12345::1]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[::ffff:300.1.1.1]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[::1%25eth0]/x", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://[1::2::3]/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://[::ffff:10.0.0.1]:8443/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://[2001:db8::1]:8443/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://[1:2:3:4:5:6:7:8]/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://[::]/x", out));
    CHECK(url::normalizeExternalPaymentUrl("https://pay.example:8443/x?a=1", out));
    CHECK_EQ(out, std::string("https://pay.example:8443/x?a=1"));
    // Deliberate divergence from the mobile vector (which prefixes this into https://mailto:a@b.c
    // and opens a nonsense URL): an explicit non-HTTP scheme is rejected on desktop.
    CHECK(!url::normalizeExternalPaymentUrl("mailto:a@b.c", out));
    CHECK(!url::normalizeExternalPaymentUrl("https:///nohost", out));
    CHECK(!url::normalizeExternalPaymentUrl("https://ex ample.com/x", out));

    CHECK(url::normalizeExternalPaymentUrl("https://pay.stash.gg/x?y=1", out));
    CHECK_EQ(out, std::string("https://pay.stash.gg/x?y=1"));
    CHECK(url::normalizeExternalPaymentUrl("  pay.stash.gg/checkout  ", out));
    CHECK_EQ(out, std::string("https://pay.stash.gg/checkout"));
    CHECK(url::normalizeExternalPaymentUrl("http://example.com", out));
    CHECK_EQ(out, std::string("http://example.com"));
    CHECK(url::normalizeExternalPaymentUrl("HTTPS://Example.com/Path", out));
    CHECK_EQ(out, std::string("HTTPS://Example.com/Path"));
    // Scheme-less text with a colon still gets https:// (Android/iOS behaviour), host must be valid.
    CHECK(url::normalizeExternalPaymentUrl("localhost:8080/x", out));
    CHECK_EQ(out, std::string("https://localhost:8080/x"));
}

static void testUrlParts() {
    CHECK_EQ(url::scheme("https://a.b/c"), std::string("https"));
    CHECK_EQ(url::scheme("HTTPS://a.b/c"), std::string("https"));
    CHECK_EQ(url::scheme("stashdemo://x"), std::string("stashdemo"));
    CHECK_EQ(url::scheme("/relative/path"), std::string(""));
    CHECK_EQ(url::scheme("no scheme:here"), std::string(""));
    CHECK_EQ(url::host("https://User:pw@Checkout.Stash.gg:443/pay/1?x#y"), std::string("checkout.stash.gg"));
    CHECK_EQ(url::host("https://[::1]:8080/x"), std::string("[::1]"));
    CHECK_EQ(url::host("mailto:a@b"), std::string(""));
    CHECK_EQ(url::origin("https://User:pw@Checkout.Stash.gg:443/pay/1?token=abc#y"), std::string("https://checkout.stash.gg:443"));
    CHECK_EQ(url::origin("https://checkout.stash.gg:8443/pay"), std::string("https://checkout.stash.gg:8443"));
    CHECK_EQ(url::origin("https://[::1]:8080/x"), std::string("https://[::1]:8080"));
    CHECK_EQ(url::origin("https://pay.example:/x"), std::string("https://pay.example"));
    CHECK_EQ(url::host("https://checkout.stash.gg:8443/pay"), std::string("checkout.stash.gg"));
    CHECK_EQ(url::origin("file:///tmp/page.html"), std::string("file://"));
    CHECK_EQ(url::origin("mailto:a@b"), std::string("mailto:"));
    CHECK_EQ(url::origin("about:blank"), std::string("about:"));
    CHECK_EQ(url::origin("/relative"), std::string(""));
}

static void testDeeplinks() {
    CHECK(url::isWebScheme("https://checkout.stash.gg/pay/1"));
    CHECK(url::isWebScheme("http://example.com"));
    CHECK(url::isWebScheme("about:blank"));
    CHECK(url::isWebScheme("javascript:void(0)"));
    CHECK(url::isWebScheme("data:text/html,x"));
    CHECK(url::isWebScheme("blob:https://x/y"));
    CHECK(url::isWebScheme("file:///tmp/x.html"));
    CHECK(url::isWebScheme("/relative"));
    CHECK(!url::isWebScheme("stashdemo://stash-pay/success"));
    CHECK(!url::isWebScheme("market://details?id=x"));
    CHECK(!url::isWebScheme("mailto:a@b.c"));

    CHECK(url::classifyDeeplinkResult("stashdemo://stash-pay/success") == url::DeeplinkResult::Success);
    CHECK(url::classifyDeeplinkResult("myapp://x/STASH-PAY/SUCCESS?y=1") == url::DeeplinkResult::Success);
    CHECK(url::classifyDeeplinkResult("bank://return/stash-pay/failure") == url::DeeplinkResult::Failure);
    CHECK(url::classifyDeeplinkResult("app://stash-pay/cancel") == url::DeeplinkResult::Cancel);
    CHECK(url::classifyDeeplinkResult("stashdemo://misc/passthrough") == url::DeeplinkResult::None);
    CHECK(url::classifyDeeplinkResult("stashdemo://stash-pay/failed") == url::DeeplinkResult::None);
    CHECK(url::classifyDeeplinkResult("") == url::DeeplinkResult::None);
}

static void testThemeParameter() {
    CHECK_EQ(url::appendThemeQueryParameter("", true), std::string(""));
    CHECK_EQ(url::appendThemeQueryParameter("https://pay.stash.gg", true), std::string("https://pay.stash.gg?theme=dark"));
    CHECK_EQ(url::appendThemeQueryParameter("https://pay.stash.gg", false), std::string("https://pay.stash.gg?theme=light"));
    CHECK_EQ(url::appendThemeQueryParameter("https://pay.stash.gg?token=abc", true),
             std::string("https://pay.stash.gg?token=abc&theme=dark"));
    std::string dedup = url::appendThemeQueryParameter("https://pay.stash.gg?theme=light&token=abc", true);
    CHECK_EQ(count(dedup, "theme="), 1);
    CHECK(contains(dedup, "theme=dark"));
    CHECK(!contains(dedup, "theme=light"));
    CHECK(contains(dedup, "token=abc"));
    std::string prefix = url::appendThemeQueryParameter("https://pay.stash.gg?themeX=1", true);
    CHECK(contains(prefix, "themeX=1"));
    CHECK(contains(prefix, "theme=dark"));
    std::string frag = url::appendThemeQueryParameter("https://pay.stash.gg?token=abc#section", true);
    CHECK_EQ(frag, std::string("https://pay.stash.gg?token=abc&theme=dark#section"));
    // Percent-encoded parameters survive untouched (iOS regression: %2B must not become +).
    std::string encoded = url::appendThemeQueryParameter("https://pay.stash.gg/p?sig=a%2Bb%3D&theme=dark", false);
    CHECK_EQ(encoded, std::string("https://pay.stash.gg/p?sig=a%2Bb%3D&theme=light"));
    CHECK_EQ(url::stripThemeQueryParameter("https://x/?theme=dark"), std::string("https://x/"));
    CHECK_EQ(url::stripThemeQueryParameter("https://x/?a=1&theme=dark&b=2#f"), std::string("https://x/?a=1&b=2#f"));

    CHECK(url::isRedirectStatus(301) && url::isRedirectStatus(302) && url::isRedirectStatus(303));
    CHECK(url::isRedirectStatus(307) && url::isRedirectStatus(308));
    CHECK(!url::isRedirectStatus(304) && !url::isRedirectStatus(200) && !url::isRedirectStatus(404));
}

// -- Theme --

static void testColors() {
    // Light or dark follows the system appearance; mobile 3.x removed the custom colour.
    CHECK_EQ(theme::cardBackgroundArgb(true), theme::kDarkBackgroundArgb);
    CHECK_EQ(theme::cardBackgroundArgb(false), theme::kLightBackgroundArgb);
    CHECK_EQ(theme::cssHex(0x80112233), std::string("#112233"));
    std::string script = theme::darkCardScript(0xFF1E1E1E);
    CHECK(contains(script, "var BG='#1E1E1E'"));
    CHECK(contains(script, "color-scheme"));
}

static void testJson() {
    std::string obj = "{ \"a\": \"x\\\"y\", \"b\": true, \"n\": 1.5, \"o\": {\"k\": [1, 2]}, \"u\": \"\\u00e9\\ud83d\\ude00\" }";
    CHECK(json::isObject(obj));
    CHECK(!json::isObject("[1]"));
    CHECK(!json::isObject(""));
    CHECK(json::isObject(" {} "));
    // Only one complete object counts: truncated, trailing text, trailing comma, bare or missing
    // keys, empty values.
    CHECK(!json::isObject("{\"a\":1"));
    CHECK(!json::isObject("{\"a\":{\"b\":1}"));
    CHECK(!json::isObject("{\"a\":1} x"));
    CHECK(!json::isObject("{\"a\":1,}"));
    CHECK(!json::isObject("{a:1}"));
    CHECK(!json::isObject("{\"a\"}"));
    CHECK(!json::isObject("{\"a\":}"));
    CHECK(!json::isObject("{\"a\":1 \"b\":2}"));
    // Values are validated against the JSON grammar, nested or not: bad literals, malformed
    // numbers, invalid escapes and unbalanced containers all reject the whole object.
    CHECK(!json::isObject("{\"allowFileUrls\":true,\"bad\":tru}"));
    CHECK(!json::isObject("{\"a\":truex}"));
    CHECK(!json::isObject("{\"a\":[1,2}"));
    CHECK(!json::isObject("{\"a\":{\"b\":}}"));
    CHECK(!json::isObject("{\"a\":[1,]}"));
    CHECK(!json::isObject("{\"a\":{\"b\":1,}}"));
    CHECK(!json::isObject("{\"a\":01}"));
    CHECK(!json::isObject("{\"a\":1.}"));
    CHECK(!json::isObject("{\"a\":+1}"));
    CHECK(!json::isObject("{\"a\":1e}"));
    CHECK(!json::isObject("{\"a\":\"\\x\"}"));
    CHECK(!json::isObject("{\"a\":\"\\u12\"}"));
    CHECK(!json::isObject("{\"a\":\"line\nbreak\"}"));
    CHECK(!json::isObject("{\"a\":{\"b\":[\"c\"}}"));
    CHECK(json::isObject("{\"a\":-0.5e+3,\"b\":[true,false,null,{\"c\":[]},[]],\"d\":\"\\/\\u00e9\"}"));
    CHECK(near(json::getNumber("{\"a\":-0.5e+3}", "a", 0), -500));
    CHECK(near(json::getNumber("{\"a\":1.5e3}", "a", 0), 1500));
    CHECK(near(json::getNumber("{\"a\":1e-2}", "a", 0), 0.01));
    CHECK(near(json::getNumber("{\"a\":640.25}", "a", 0), 640.25));
    CHECK(near(json::getNumber("{\"a\":0}", "a", 7), 0));
    // Number parsing ignores a decimal-comma process locale.
    if (std::setlocale(LC_NUMERIC, "de_DE.UTF-8") != nullptr || std::setlocale(LC_NUMERIC, "de-DE") != nullptr) {
        CHECK(near(json::getNumber("{\"a\":0.55}", "a", 0), 0.55));
        CHECK(near(parseSurfaceConfig("{\"preferredContentWidth\":640.5}").preferredContentWidth, 640.5));
        std::setlocale(LC_NUMERIC, "C");
    }
    CHECK_EQ(json::getString("{\"u\":\"https://x/?a=1\\u0026b=2\\/c\"}", "u", ""), std::string("https://x/?a=1&b=2/c"));
    std::string deep = "{\"a\":";
    for (int k = 0; k < 100; k++) {
        deep += "[";
    }
    CHECK(!json::isObject(deep));
    std::string truncatedRaw;
    CHECK(!json::getRaw("{\"a\":false", "a", truncatedRaw));
    CHECK(json::getBool("{\"a\":false", "a", true));
    CHECK(json::getBool("{\"a\":false,\"b\":1", "a", true));
    CHECK_EQ(json::getString(obj, "a", ""), std::string("x\"y"));
    CHECK(json::getBool(obj, "b", false));
    CHECK(json::getBool(obj, "missing", true));
    CHECK(near(json::getNumber(obj, "n", 0), 1.5));
    CHECK(near(json::getNumber(obj, "a", 7), 7));
    CHECK(near(json::getNumber(obj, "o", 7), 7));
    std::string raw;
    CHECK(json::getRaw(obj, "o", raw) && raw == "{\"k\": [1, 2]}");
    CHECK(!json::getRaw(obj, "zzz", raw));
    CHECK_EQ(json::getString(obj, "u", ""), std::string("\xC3\xA9\xF0\x9F\x98\x80"));
    CHECK(!json::getRaw("{\"a\":", "a", raw));
    CHECK(!json::getRaw("not json", "a", raw));
    CHECK_EQ(json::object({{"url", "https://x/?a=\"1\""}, {"reason", "insecure_http"}}),
             std::string("{\"url\":\"https://x/?a=\\\"1\\\"\",\"reason\":\"insecure_http\"}"));
    CHECK_EQ(json::escape("a\nb\tc\\"), std::string("a\\nb\\tc\\\\"));
    CHECK_EQ(json::dataToPayload("\"order-1\""), std::string("order-1"));
    // Lone surrogates become U+FFFD; a pair still decodes.
    CHECK_EQ(json::unescape("a\\ud800b"), std::string("a\xEF\xBF\xBD" "b"));
    CHECK_EQ(json::unescape("\\udc00"), std::string("\xEF\xBF\xBD"));
    CHECK_EQ(json::unescape("\\ud83d\\ude00"), std::string("\xF0\x9F\x98\x80"));
    CHECK_EQ(json::unescape("\\ud83dx"), std::string("\xEF\xBF\xBDx"));
    // U+0000 would cut the payload at the C ABI boundary.
    CHECK_EQ(json::unescape("a\\u0000b"), std::string("a\xEF\xBF\xBD" "b"));
    CHECK_EQ(json::dataToPayload("\"a\\u0000b\""), std::string("a\xEF\xBF\xBD" "b"));
    CHECK_EQ(json::dataToPayload("{\"id\":1}"), std::string("{\"id\":1}"));
    CHECK_EQ(json::dataToPayload(""), std::string(""));
    CHECK_EQ(json::dataToPayload("null"), std::string(""));
}

// -- Config --

static void testConfigDefaults() {
    // The mobile 3.x card defaults.
    SurfaceConfig card = parseSurfaceConfig("");
    CHECK(near(card.preferredContentWidth, 400));
    CHECK(near(card.preferredContentHeight, 560));
    CHECK(near(card.maximumContentHeight, 720));
    CHECK(near(card.edgeMargin, 16));
    CHECK(card.autoClose);
    CHECK(card.allowDismiss);
    CHECK(card.presentation == Presentation::Attached);
    CHECK(!card.allowFileUrls);
}

static void testConfigParsing() {
    std::string cardJson =
        "{\"preferredContentWidth\":480,\"preferredContentHeight\":600,\"maximumContentHeight\":0,\"edgeMargin\":24,"
        "\"autoClose\":false,\"allowDismiss\":false,\"presentation\":\"window\",\"allowFileUrls\":true,"
        "\"backgroundColor\":\"#1e1e1e\",\"width\":640,\"unknownKey\":{\"x\":1}}";
    SurfaceConfig card = parseSurfaceConfig(cardJson);
    CHECK(near(card.preferredContentWidth, 480));
    CHECK(near(card.preferredContentHeight, 600));
    // 0 is valid: the expanded card takes all available height.
    CHECK(near(card.maximumContentHeight, 0));
    CHECK(near(card.edgeMargin, 24));
    CHECK(!card.autoClose);
    CHECK(!card.allowDismiss);
    CHECK(card.presentation == Presentation::Window);
    CHECK(card.allowFileUrls);

    // Normalization, as on mobile: invalid dimensions take their defaults.
    SurfaceConfig invalid = parseSurfaceConfig(
        "{\"preferredContentWidth\":0,\"preferredContentHeight\":-3,\"maximumContentHeight\":-1,\"edgeMargin\":-5}");
    CHECK(near(invalid.preferredContentWidth, 400));
    CHECK(near(invalid.preferredContentHeight, 560));
    CHECK(near(invalid.maximumContentHeight, 720));
    CHECK(near(invalid.edgeMargin, 16));
    SurfaceConfig typed;
    typed.preferredContentWidth = std::nan("");
    typed.maximumContentHeight = INFINITY;
    typed.edgeMargin = 0;
    SurfaceConfig normalized = normalizedConfig(typed);
    CHECK(near(normalized.preferredContentWidth, 400));
    CHECK(near(normalized.maximumContentHeight, 720));
    CHECK(near(normalized.edgeMargin, 0));

    // A truncated or garbled config never leaks a partial read: every field takes its default.
    SurfaceConfig malformed = parseSurfaceConfig("{\"autoClose\":false");
    CHECK(malformed.autoClose);
    CHECK(!malformed.allowFileUrls);
    SurfaceConfig malformedFile = parseSurfaceConfig("{\"allowFileUrls\":true,\"autoClose\":false");
    CHECK(!malformedFile.allowFileUrls);
    CHECK(malformedFile.autoClose);
    SurfaceConfig trailing = parseSurfaceConfig("{\"allowDismiss\":false} extra");
    CHECK(trailing.allowDismiss);
    SurfaceConfig badLiteral = parseSurfaceConfig("{\"allowFileUrls\":true,\"bad\":tru}");
    CHECK(!badLiteral.allowFileUrls);
    SurfaceConfig notObject = parseSurfaceConfig("[1,2]");
    CHECK(notObject.autoClose);
}

static void testCardGeometry() {
    SurfaceConfig card = parseSurfaceConfig("{}");
    // Room for everything: 400 wide, resting 560, expanded 720.
    CardGeometry g = resolveCardGeometry(card, 1920, 1080);
    CHECK(near(g.width, 400) && near(g.restingHeight, 560) && near(g.expandedHeight, 720));
    // Available space wins: a 1280 x 720 host leaves 688 of height after the 16 margins.
    g = resolveCardGeometry(card, 1280, 720);
    CHECK(near(g.width, 400) && near(g.restingHeight, 560) && near(g.expandedHeight, 688));
    g = resolveCardGeometry(card, 1280, 500);
    CHECK(near(g.restingHeight, 468) && near(g.expandedHeight, 468));
    g = resolveCardGeometry(card, 300, 900);
    CHECK(near(g.width, 268));
    // Maximum 0: the expanded card takes all available height.
    g = resolveCardGeometry(parseSurfaceConfig("{\"maximumContentHeight\":0}"), 1920, 1080);
    CHECK(near(g.expandedHeight, 1048) && near(g.restingHeight, 560));
    // A maximum below the preferred height limits the resting height too.
    g = resolveCardGeometry(parseSurfaceConfig("{\"maximumContentHeight\":500}"), 1920, 1080);
    CHECK(near(g.restingHeight, 500) && near(g.expandedHeight, 500));
    // The margin follows the config.
    g = resolveCardGeometry(parseSurfaceConfig("{\"edgeMargin\":100,\"maximumContentHeight\":0}"), 1920, 1080);
    CHECK(near(g.expandedHeight, 880));
    // Available space takes precedence over minimum dimensions.
    g = resolveCardGeometry(card, 100, 100);
    CHECK(near(g.width, 68) && near(g.restingHeight, 68) && near(g.expandedHeight, 68));
    g = resolveCardGeometry(parseSurfaceConfig("{\"edgeMargin\":200}"), 500, 500);
    CHECK(near(g.width, 100) && near(g.expandedHeight, 100));
    g = resolveCardGeometry(parseSurfaceConfig("{\"edgeMargin\":300}"), 500, 500);
    CHECK(near(g.width, 0) && near(g.expandedHeight, 0));
    // No host: the preferred size, expanded to the maximum, or to the preferred height when it is 0.
    g = resolveCardGeometry(card, 0, 0);
    CHECK(near(g.width, 400) && near(g.restingHeight, 560) && near(g.expandedHeight, 720));
    g = resolveCardGeometry(parseSurfaceConfig("{\"maximumContentHeight\":0}"), 0, 0);
    CHECK(near(g.expandedHeight, 560));
}

// -- Script --

static void testScript() {
    std::string webkit = STASH_SDK_SCRIPT_WEBKIT;
    std::string webview2 = STASH_SDK_SCRIPT_WEBVIEW2;
    // The mobile 3.1 surface (docs/stash-sdk-js.md), with the same aliases.
    const char *functions[] = {"s.onPaymentSuccess=", "s.onPaymentFailure=", "s.lock=s.onPurchaseProcessing=",
                               "s.unlock=s.onProcessingCompleted=", "s.expand=", "s.collapse=", "s.externalBrowser=",
                               "s.openExternalBrowser=", "s.openLink=", "s.triggerHaptic=", "s.getTelemetry="};
    for (const char *fn : functions) {
        CHECK_EQ(count(webkit, fn), 1);
        CHECK_EQ(count(webview2, fn), 1);
    }
    CHECK_EQ(count(webkit, "window.close=function()"), 1);
    // Nothing else: eleven definitions (two carry the older aliases); 3.0 removed setPaymentChannel
    // and opt-in.
    CHECK_EQ(count(webkit, ";s.") + count(webkit, "}s."), 11);
    CHECK_EQ(count(webview2, ";s.") + count(webview2, "}s."), 11);
    CHECK(!contains(webkit, "setPaymentChannel"));
    CHECK(!contains(webkit, "optin"));
    CHECK(contains(webkit, "if(window!==window.top)return;"));
    CHECK(contains(webkit, "window.webkit.messageHandlers[n].postMessage(d)"));
    CHECK(contains(webkit, "messageHandlers." STASH_SDK_MSG_TELEMETRY ".postMessage({})"));
    CHECK(!contains(webkit, "chrome.webview"));
    CHECK(contains(webview2, "window.chrome.webview.postMessage({type:n,data:d})"));
    CHECK(contains(webview2, "m.type!=='" STASH_SDK_MSG_TELEMETRY_REPLY "'"));
    CHECK(!contains(webview2, "messageHandlers"));
    // The mobile argument rules: keepOpen only when true, the long haptic for 'long' or 1.
    CHECK(contains(webkit, "keepOpen:o===true||!!(o&&o.keepOpen===true)"));
    CHECK(contains(webkit, "type:t===1||t==='long'?'long':'short'"));
    CHECK(contains(webkit, "o==null?'':typeof o==='string'?o:JSON.stringify(o)"));
    CHECK(contains(webkit, "post('" STASH_SDK_MSG_WINDOW_CLOSE "'") || contains(webkit, "send('" STASH_SDK_MSG_WINDOW_CLOSE "'"));
}

// -- Session --

struct RecordingHost : SessionHost {
    std::vector<std::pair<std::string, std::string>> events;
    std::vector<std::string> browser;
    std::vector<std::string> deeplinks;
    std::vector<std::string> logs;
    int closes = 0;
    void emitEvent(const std::string &type, const std::string &payload) override { events.push_back({type, payload}); }
    void closeSurface() override { closes++; }
    void log(const std::string &message) override { logs.push_back(message); }
    void openSystemBrowser(const std::string &u) override { browser.push_back(u); }
    void openDeeplinkExternally(const std::string &u) override { deeplinks.push_back(u); }
    bool has(const char *type) const {
        for (auto &e : events) {
            if (e.first == type) {
                return true;
            }
        }
        return false;
    }
    int countType(const char *type) const {
        int n = 0;
        for (auto &e : events) {
            if (e.first == type) {
                n++;
            }
        }
        return n;
    }
};

static SurfaceConfig cardConfig(const char *json = "{}") {
    return parseSurfaceConfig(json);
}

static void testSuccessAutoClose() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    CHECK(s.isPresented());
    s.handleMessage(STASH_SDK_MSG_PAYMENT_SUCCESS, "order-1");
    CHECK_EQ(h.closes, 1);
    CHECK_EQ(h.events.size(), size_t(1));
    CHECK_EQ(h.events[0].first, std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
    CHECK_EQ(h.events[0].second, std::string("order-1"));
    CHECK(!s.isPresented());
    CHECK(s.isFinished());
    // Once-guard: duplicates and later signals are dropped, no cardDismissed.
    s.handlePaymentSuccess("order-2");
    s.handlePaymentFailure();
    s.handleWindowClose();
    CHECK(s.requestUserDismiss() == false);
    s.dismiss();
    CHECK_EQ(h.events.size(), size_t(1));
    CHECK_EQ(h.closes, 1);
}

static void testFailureAutoClose() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleLock();
    CHECK(s.isPurchaseProcessing());
    s.handlePaymentFailure();
    CHECK(!s.isPurchaseProcessing());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE), 1);
    CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED));
    CHECK_EQ(h.closes, 1);
    s.handlePaymentSuccess("late");
    CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
}

static void testAutoCloseOff() {
    RecordingHost h;
    Session s(h, cardConfig("{\"autoClose\":false}"), false);
    s.handlePaymentFailure();
    CHECK(s.isPresented());
    CHECK_EQ(h.closes, 0);
    // Retry from failure to success is legitimate with autoClose off.
    s.handlePaymentSuccess("{\"id\":1}");
    CHECK(s.isPresented());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE), 1);
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS), 1);
    CHECK_EQ(h.events.back().second, std::string("{\"id\":1}"));
    // The page (or user) closes afterwards: cardDismissed fires exactly once.
    s.handleWindowClose();
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
    CHECK_EQ(h.closes, 1);
    s.handleWindowClose();
    s.dismiss();
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
}

static void testUserDismissPaths() {
    {
        RecordingHost h;
        Session s(h, cardConfig(), false);
        CHECK(s.requestUserDismiss());
        CHECK_EQ(h.closes, 1);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
        CHECK(!s.isPresented());
    }
    {
        RecordingHost h;
        Session s(h, cardConfig(), false);
        s.dismiss();
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
        CHECK_EQ(h.closes, 1);
    }
    {
        RecordingHost h;
        Session s(h, cardConfig(), false);
        s.reset();
        CHECK_EQ(h.closes, 1);
        CHECK(h.events.empty());
        CHECK(!s.isPresented());
    }
    {
        // stash-pay/cancel behaves like window.close.
        RecordingHost h;
        Session s(h, cardConfig(), false);
        CHECK(s.decideMainFrameNavigation("stashdemo://stash-pay/cancel") == NavigationDecision::Cancel);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
        CHECK(h.deeplinks.empty());
    }
}

// lock() / unlock(): no host events (mobile 3.x has no callback for them); while locked the
// player cannot close the card and window.close() is ignored.
static void testLock() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleMessage(STASH_SDK_MSG_LOCK, "{}");
    CHECK(s.isPurchaseProcessing());
    CHECK(h.events.empty());
    CHECK(!s.requestUserDismiss());
    s.handleWindowClose();
    CHECK(s.isPresented());
    CHECK_EQ(h.closes, 0);
    s.handleMessage(STASH_SDK_MSG_UNLOCK, "{}");
    CHECK(!s.isPurchaseProcessing());
    CHECK(h.events.empty());
    CHECK(s.requestUserDismiss());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
}

static void testProgrammaticDismissDuringProcessing() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleLock();
    s.dismiss();
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
    CHECK(!s.isPurchaseProcessing());
}

static void testCardAllowDismiss() {
    RecordingHost h;
    Session s(h, parseSurfaceConfig("{\"allowDismiss\":false}"), false);
    CHECK(!s.requestUserDismiss());
    CHECK(s.isPresented());
    // window.close still works with allowDismiss off.
    s.handleWindowClose();
    CHECK(!s.isPresented());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED), 1);
}

// An integrator dismissing from inside the dismissal callback: one dismissal, one surface close.
struct ReentrantDismissHost : RecordingHost {
    Session *session = nullptr;
    void emitEvent(const std::string &type, const std::string &payload) override {
        RecordingHost::emitEvent(type, payload);
        if (type == STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED && session != nullptr) {
            session->dismiss();
        }
    }
};

static void testReentrantDismissFromCallback() {
    ReentrantDismissHost h;
    Session s(h, cardConfig(), false);
    h.session = &s;
    s.handleMessage(STASH_SDK_MSG_WINDOW_CLOSE, "{}");
    CHECK_EQ(h.events.size(), size_t(1));
    CHECK_EQ(h.events[0].first, std::string(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED));
    CHECK_EQ(h.closes, 1);
    CHECK(!s.isPresented());
}

// The surface is already closed and the session finished when a terminal callback runs, so the
// next checkout can be opened from inside it.
struct PresentedDuringResultHost : RecordingHost {
    Session *session = nullptr;
    bool presentedDuringResult = true;
    int closesDuringResult = -1;
    void emitEvent(const std::string &type, const std::string &payload) override {
        RecordingHost::emitEvent(type, payload);
        if (type == STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS && session != nullptr) {
            presentedDuringResult = session->isPresented();
            closesDuringResult = closes;
        }
    }
};

static void testResultFinishesBeforeCallback() {
    PresentedDuringResultHost h;
    Session s(h, cardConfig(), false);
    h.session = &s;
    s.handleMessage(STASH_SDK_MSG_PAYMENT_SUCCESS, "order");
    CHECK(!h.presentedDuringResult);
    CHECK_EQ(h.closesDuringResult, 1);
}

// expand() / collapse() select the height; repeats are ignored and a finished card ignores both.
struct ExpandHost : RecordingHost {
    std::vector<bool> applied;
    void applyExpanded(bool expanded) override { applied.push_back(expanded); }
};

static void testExpandCollapse() {
    ExpandHost h;
    Session s(h, cardConfig(), false);
    CHECK(!s.isExpanded());
    s.handleMessage(STASH_SDK_MSG_COLLAPSE, "{}");
    CHECK(h.applied.empty());
    s.handleMessage(STASH_SDK_MSG_EXPAND, "{}");
    s.handleMessage(STASH_SDK_MSG_EXPAND, "{}");
    CHECK(s.isExpanded());
    s.handleMessage(STASH_SDK_MSG_COLLAPSE, "{}");
    CHECK(!s.isExpanded());
    CHECK_EQ(h.applied.size(), size_t(2));
    CHECK(h.applied[0] == true);
    CHECK(h.applied[1] == false);
    CHECK(h.events.empty());
    s.dismiss();
    s.handleMessage(STASH_SDK_MSG_EXPAND, "{}");
    CHECK_EQ(h.applied.size(), size_t(2));
}

// triggerHaptic is defined on desktop and does nothing; unknown names are only logged.
static void testHapticAndUnknownMessages() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleMessage(STASH_SDK_MSG_TRIGGER_HAPTIC, "{\"type\":\"long\"}");
    CHECK(h.events.empty());
    CHECK(h.logs.empty());
    s.handleMessage("stashOptin", "email");
    CHECK(h.events.empty());
    CHECK_EQ(h.logs.size(), size_t(1));
    CHECK(s.isPresented());
}

static void testExternalPayment() {
    RecordingHost h;
    Session s(h, cardConfig(), true);
    s.handleLock();
    s.handleMessage(STASH_SDK_MSG_EXTERNAL_PAYMENT, "{\"url\":\"pay.example.com/x?a=1\",\"keepOpen\":false}");
    CHECK_EQ(h.closes, 1);
    CHECK(!s.isPresented());
    CHECK(!s.isPurchaseProcessing());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT), 1);
    CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED));
    std::string themed = "https://pay.example.com/x?a=1&theme=dark";
    CHECK_EQ(h.events[0].second, themed);
    CHECK_EQ(h.browser.size(), size_t(1));
    CHECK_EQ(h.browser[0], themed);
}

// externalBrowser(url, {keepOpen: true}): the browser opens, the card stays, and the event is
// informational. A bare URL string (an older page) still works and closes the card.
static void testExternalBrowserKeepOpen() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleMessage(STASH_SDK_MSG_EXTERNAL_PAYMENT, "{\"url\":\"https://pay.example.com/x\",\"keepOpen\":true}");
    CHECK(s.isPresented());
    CHECK_EQ(h.closes, 0);
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT), 1);
    CHECK_EQ(h.browser.size(), size_t(1));
    CHECK_EQ(h.browser[0], std::string("https://pay.example.com/x?theme=light"));
    // The card then ends with its own events.
    s.handleMessage(STASH_SDK_MSG_PAYMENT_SUCCESS, "");
    CHECK(!s.isPresented());
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS), 1);

    RecordingHost bare;
    Session older(bare, cardConfig(), false);
    older.handleMessage(STASH_SDK_MSG_EXTERNAL_PAYMENT, "https://pay.example.com/y");
    CHECK(!older.isPresented());
    CHECK_EQ(bare.browser.size(), size_t(1));
}

struct ClockHost : RecordingHost {
    int64_t now = 1000;
    int64_t nowUnixMs() const override { return now; }
};

static void testTelemetry() {
    ClockHost h;
    Session s(h, cardConfig(), false);
    TelemetryFacts f;
    f.platform = "windows";
    f.manufacturer = "Contoso";
    f.memoryBytes = 17179869184LL;
    f.osVersion = "10.0.26100";
    f.appId = "com.stash.native.desktop";
    f.webViewEngine = "webview2";
    f.webViewVersion = "158.0.4370.61";
    f.windowWidth = 1280;
    f.windowHeight = 720;
    f.cardWidth = 480.5;
    f.cardHeight = 600;
    std::string before = s.telemetryJson(f);
    // The keys in the mobile order, unknown values null, before the page finished.
    const char *expected =
        "{\"schemaVersion\":1,\"platform\":\"windows\","
        "\"hardware\":{\"manufacturer\":\"Contoso\",\"model\":null,\"memoryBytes\":17179869184},"
        "\"os\":{\"version\":\"10.0.26100\",\"apiLevel\":null},"
        "\"app\":{\"id\":\"com.stash.native.desktop\",\"version\":null,\"build\":null,\"targetSdkVersion\":null},"
        "\"runtime\":{\"sdkVersion\":\"" STASH_NATIVE_DESKTOP_VERSION "\",\"webViewEngine\":\"webview2\","
        "\"webViewPackage\":null,\"webViewVersion\":\"158.0.4370.61\"},"
        "\"presentation\":{\"state\":\"resting\",\"keyboardVisible\":null,\"window\":{\"width\":1280,\"height\":720},"
        "\"card\":{\"width\":480.50,\"height\":600},"
        "\"safeAreaInsets\":{\"top\":null,\"right\":null,\"bottom\":null,\"left\":null},"
        "\"fold\":{\"state\":null,\"orientation\":null,\"separating\":null},"
        "\"orientationPreference\":null,\"portraitApplied\":null,\"multiWindow\":null},"
        "\"power\":{\"lowPowerMode\":null,\"thermalState\":null},"
        "\"timing\":{\"firstCallAt\":1000,\"pageLoadStartedAt\":1000,\"pageLoadedAt\":null,\"pageLoadTimeMs\":null}}";
    CHECK_EQ(before, std::string(expected));
    CHECK(json::isObject(before));
    const std::string originalLocale = std::setlocale(LC_NUMERIC, nullptr);
    bool commaLocale = false;
    for (const char *candidate : {"de_DE.UTF-8", "de_DE", "German_Germany.1252"}) {
        if (std::setlocale(LC_NUMERIC, candidate)) {
            commaLocale = true;
            CHECK_EQ(s.telemetryJson(f), before);
            CHECK_EQ(std::string(std::localeconv()->decimal_point), std::string(","));
            break;
        }
    }
#if defined(__APPLE__) || defined(_WIN32)
    CHECK(commaLocale);
#else
    (void)commaLocale;
#endif
    std::setlocale(LC_NUMERIC, originalLocale.c_str());
    // After the page finished and the page expanded the card; firstCallAt stays the first call.
    h.now = 1500;
    s.handlePageFinished(420.4);
    s.handleMessage(STASH_SDK_MSG_EXPAND, "{}");
    h.now = 2000;
    std::string after = s.telemetryJson(f);
    CHECK(contains(after, "\"state\":\"expanded\""));
    CHECK(contains(after, "\"timing\":{\"firstCallAt\":1000,\"pageLoadStartedAt\":1000,\"pageLoadedAt\":1500,\"pageLoadTimeMs\":420}"));
    // A missing window or card size is null, not a half-filled object.
    f.windowWidth = -1;
    CHECK(contains(s.telemetryJson(f), "\"window\":null"));
}

static void testEmbeddedNulPayload() {
    // A string message with U+0000 inside (WebKit posts strings verbatim) reaches the ABI as
    // U+FFFD, the same as the WebView2 JSON path, instead of truncating at the NUL.
    RecordingHost h;
    Session s(h, cardConfig(), false);
    std::string payload("order", 5);
    payload += '\0';
    payload += "1";
    s.handleMessage(STASH_SDK_MSG_PAYMENT_SUCCESS, payload);
    CHECK_EQ(h.events[0].first, std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
    CHECK_EQ(h.events[0].second, std::string("order\xEF\xBF\xBD" "1"));
}

static void testExternalPaymentRejected() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleExternalPayment("javascript:alert(1)?token=secret");
    // The rejection log names the scheme only; the value itself never reaches a host log.
    CHECK(!h.logs.empty());
    CHECK(contains(h.logs.back(), "scheme javascript"));
    CHECK(!contains(h.logs.back(), "secret"));
    s.handleExternalPayment("");
    CHECK(s.isPresented());
    CHECK(h.events.empty());
    CHECK(h.browser.empty());
}

static void testOpenLink() {
    RecordingHost h;
    Session s(h, cardConfig(), true);
    s.handleMessage(STASH_SDK_MSG_OPEN_LINK, "stash.gg/terms");
    CHECK(s.isPresented());
    CHECK(h.events.empty());
    CHECK_EQ(h.closes, 0);
    CHECK_EQ(h.browser.size(), size_t(1));
    // No theme parameter on openLink.
    CHECK_EQ(h.browser[0], std::string("https://stash.gg/terms"));
    s.handleOpenLink("file:///etc/passwd");
    CHECK_EQ(h.browser.size(), size_t(1));
}

static void testNewWindow() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handleNewWindow("");
    s.handleNewWindow("about:blank");
    CHECK(h.browser.empty() && h.deeplinks.empty());
    s.handleNewWindow("https://www.paypal.com/checkout");
    CHECK_EQ(h.browser.size(), size_t(1));
    CHECK_EQ(h.browser[0], std::string("https://www.paypal.com/checkout"));
    s.handleNewWindow("stashdemo://open");
    CHECK_EQ(h.deeplinks.size(), size_t(1));
    CHECK(s.isPresented());
    CHECK(h.events.empty());

    // Parity pin: Android and iOS hand a new-window deeplink to the OS without reading it, so a
    // stash-pay result in a new window is not a bridge flow on desktop either.
    RecordingHost h2;
    Session s2(h2, cardConfig(), false);
    s2.handleNewWindow("bankapp://stash-pay/success?order=1");
    CHECK(!h2.has(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
    CHECK_EQ(h2.deeplinks.size(), size_t(1));
    CHECK(s2.isPresented());
    CHECK(h2.events.empty());
}

static void testNavigationPolicy() {
    {
        RecordingHost h;
        Session s(h, cardConfig(), false);
        CHECK(s.decideMainFrameNavigation("https://checkout.stash.gg/pay/1?token=signed") == NavigationDecision::Load);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION), 1);
        CHECK_EQ(h.events[0].second, std::string("https://checkout.stash.gg"));
        // After the first finished load a blocked navigation cancels and the page stays.
        s.handlePageFinished(10);
        CHECK(s.decideMainFrameNavigation("http://insecure.example.com") == NavigationDecision::Cancel);
        CHECK(s.decideMainFrameNavigation("file:///tmp/page.html") == NavigationDecision::Cancel);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION_BLOCKED), 2);
        CHECK(contains(h.events[2].second, "\"reason\":\"insecure_http\""));
        CHECK(contains(h.events[3].second, "\"reason\":\"file_urls_disabled\""));
        CHECK(s.isPresented());
        CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        // Sub-frames follow the same scheme policy; a refused frame never tears down the page.
        CHECK(s.decideSubFrameNavigation("file:///tmp/frame.html") == NavigationDecision::Cancel);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION_BLOCKED), 3);
        CHECK(contains(h.events[4].second, "\"reason\":\"file_urls_disabled\""));
        CHECK(s.decideSubFrameNavigation("https://acs.bank.example/challenge") == NavigationDecision::Load);
        CHECK(s.isPresented());
        CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        CHECK(s.decideMainFrameNavigation("about:blank") == NavigationDecision::Load);
        CHECK(s.decideMainFrameNavigation("blob:https://x/y") == NavigationDecision::Load);
        // Other deeplinks: handed to the OS silently, no event, checkout stays open.
        CHECK(s.decideMainFrameNavigation("mailto:help@stash.gg") == NavigationDecision::Cancel);
        CHECK_EQ(h.deeplinks.size(), size_t(1));
        CHECK(s.isPresented());
        CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT));
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION), 3);
    }
    {
        RecordingHost h;
        Session s(h, cardConfig("{\"allowFileUrls\":true}"), false);
        CHECK(s.decideMainFrameNavigation("file:///tmp/page.html") == NavigationDecision::Load);
        CHECK(s.decideSubFrameNavigation("file:///tmp/frame.html") == NavigationDecision::Load);
        CHECK(s.decideSubFrameNavigation("https://acs.bank.example/challenge") == NavigationDecision::Load);
        CHECK(s.decideSubFrameNavigation("http://acs.bank.example/challenge") == NavigationDecision::Cancel);
        CHECK(s.decideSubFrameNavigation("bankapp://stash-pay/failure") == NavigationDecision::Cancel);
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE), 1);
        CHECK(!s.isPresented());
    }
    {
        // A block before the first load completes fails fast: navigationBlocked then networkError.
        RecordingHost h;
        Session s(h, cardConfig(), false);
        CHECK(s.decideMainFrameNavigation("http://checkout.example.com/pay") == NavigationDecision::Cancel);
        CHECK_EQ(h.events.size(), size_t(2));
        CHECK_EQ(h.events[0].first, std::string(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION_BLOCKED));
        CHECK_EQ(h.events[1].first, std::string(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        CHECK(!s.isPresented());
        CHECK_EQ(h.closes, 1);
        RecordingHost h2;
        Session s2(h2, cardConfig(), false);
        CHECK(s2.decideMainFrameNavigation("file:///tmp/page.html") == NavigationDecision::Cancel);
        CHECK(h2.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        CHECK(!s2.isPresented());
        // A refused sub-frame before the first load is not a fail-fast: the main document is still coming.
        RecordingHost h3;
        Session s3(h3, cardConfig(), false);
        CHECK(s3.decideSubFrameNavigation("file:///tmp/frame.html") == NavigationDecision::Cancel);
        CHECK(h3.has(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION_BLOCKED));
        CHECK(!h3.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        CHECK(s3.isPresented());
        // Surrounding whitespace never slips a URL past the policy: trimmed once, then classified.
        RecordingHost h4;
        Session s4(h4, cardConfig(), false);
        CHECK(s4.decideMainFrameNavigation(" file:///tmp/page.html") == NavigationDecision::Cancel);
        CHECK(contains(h4.events[0].second, "\"url\":\"file://\""));
        CHECK(contains(h4.events[0].second, "\"reason\":\"file_urls_disabled\""));
        CHECK(h4.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        RecordingHost h5;
        Session s5(h5, cardConfig(), false);
        CHECK(s5.decideSubFrameNavigation("\thttp://acs.bank.example/challenge\n") == NavigationDecision::Cancel);
        CHECK(contains(h5.events[0].second, "\"reason\":\"insecure_http\""));
        CHECK(!h5.has(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR));
        CHECK(s5.isPresented());
        CHECK(s5.decideMainFrameNavigation("  https://checkout.stash.gg/pay/2  ") == NavigationDecision::Load);
        // The navigation payload is the origin: no path, query or token, no whitespace.
        CHECK_EQ(h5.events[1].second, std::string("https://checkout.stash.gg"));
    }
    {
        // stash-pay/success via deeplink: success with an empty order, once-guarded like the bridge.
        RecordingHost h;
        Session s(h, cardConfig(), false);
        s.decideMainFrameNavigation("stashdemo://stash-pay/success?x=1");
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS), 1);
        CHECK_EQ(h.events[0].second, std::string(""));
        s.decideMainFrameNavigation("stashdemo://stash-pay/success");
        CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS), 1);
        // Finished sessions cancel everything.
        CHECK(s.decideMainFrameNavigation("https://checkout.stash.gg/") == NavigationDecision::Cancel);
    }
}

static void testPageLoadedAndNetworkError() {
    RecordingHost h;
    Session s(h, cardConfig(), false);
    s.handlePageFinished(123.6);
    s.handlePageFinished(999);
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED), 1);
    CHECK_EQ(h.events[0].second, std::string("124"));
    s.handleNetworkError();
    CHECK_EQ(h.closes, 1);
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR), 1);
    CHECK(!h.has(STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED));
    CHECK(!s.isPresented());
    s.handleNetworkError();
    CHECK_EQ(h.countType(STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR), 1);
}

static void testThemedUrl() {
    RecordingHost h;
    Session dark(h, cardConfig(), true);
    CHECK(dark.themeIsDark());
    CHECK_EQ(dark.themedUrl("https://x/?theme=light"), std::string("https://x/?theme=dark"));
    // The system appearance decides; a backgroundColor key (removed in 3.0) is ignored.
    Session light(h, cardConfig("{\"backgroundColor\":\"#000000\"}"), false);
    CHECK(!light.themeIsDark());
    CHECK_EQ(light.themedUrl("https://x/"), std::string("https://x/?theme=light"));
}

static void testVersion() {
    std::string v = STASH_NATIVE_DESKTOP_VERSION;
    CHECK(!v.empty());
    // The numeric parts the Windows version resources use spell the same version.
    CHECK_EQ(v, std::to_string(STASH_NATIVE_DESKTOP_VERSION_MAJOR) + "." + std::to_string(STASH_NATIVE_DESKTOP_VERSION_MINOR) + "." +
                    std::to_string(STASH_NATIVE_DESKTOP_VERSION_PATCH));
}

int main() {
    testUrlNormalization();
    testUrlParts();
    testDeeplinks();
    testThemeParameter();
    testColors();
    testJson();
    testConfigDefaults();
    testConfigParsing();
    testCardGeometry();
    testScript();
    testSuccessAutoClose();
    testFailureAutoClose();
    testAutoCloseOff();
    testUserDismissPaths();
    testLock();
    testProgrammaticDismissDuringProcessing();
    testCardAllowDismiss();
    testReentrantDismissFromCallback();
    testResultFinishesBeforeCallback();
    testExpandCollapse();
    testHapticAndUnknownMessages();
    testExternalPayment();
    testExternalBrowserKeepOpen();
    testTelemetry();
    testExternalPaymentRejected();
    testEmbeddedNulPayload();
    testOpenLink();
    testNewWindow();
    testNavigationPolicy();
    testPageLoadedAndNetworkError();
    testThemedUrl();
    testVersion();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
