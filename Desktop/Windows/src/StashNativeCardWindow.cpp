// Win32 surface: a dimmed layered backdrop over the host client area with the card on it. The
// card is the web content with rounded corners, at the resting or expanded height from the shared
// geometry, with a spinner until the page loads. Esc and a click on the backdrop ask the session
// to dismiss; host resizes are tracked. Or a standalone top-level window for editor play mode.

#include "StashNativeCardPrivate.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>

#include "StashDesktopTheme.h"
#include "StashDesktopUrl.h"

namespace stash {
namespace desktop {
namespace win {

static const wchar_t *kClassBackdrop = L"StashNativeDesktopBackdrop";
static const wchar_t *kClassCard = L"StashNativeDesktopCard";
static const wchar_t *kClassSpinner = L"StashNativeDesktopSpinner";
static const wchar_t *kClassStandalone = L"StashNativeDesktopStandalone";

static const int kCornerRadiusPt = 14;
static const int kSpinnerSizePt = 44;
static const int kBackdropTargetAlpha = 102;  // 40% black: dim enough to separate the card from the game, light enough to keep it visible
static const DWORD kResizeMs = 220;

bool Presenter::classesRegistered_ = false;

static double dpiScale(HWND hwnd) {
    UINT dpi = hwnd != nullptr ? GetDpiForWindow(hwnd) : 0;
    if (dpi == 0) {
        dpi = GetDpiForSystem();
    }
    return dpi > 0 ? dpi / 96.0 : 1.0;
}

static COLORREF colorFromArgb(uint32_t argb) {
    return RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
}

// The system's "Show animations in Windows" setting, as Reduce Motion on macOS.
static bool animationsEnabled() {
    BOOL enabled = TRUE;
    return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) || enabled;
}

// -- Window procedures ----------------------------------------------------------------------

static LRESULT CALLBACK BackdropProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Presenter &presenter = Core::instance().presenter();
    switch (msg) {
        case WM_LBUTTONDOWN:
            Core::instance().requestUserDismiss();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            HBRUSH brush = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(dc, &ps.rcPaint, brush);
            DeleteObject(brush);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wParam == TIMER_LAYOUT) {
                if (presenter.layout()) {
                    webview::applyBounds();
                }
                return 0;
            }
            if (wParam == TIMER_FADE) {
                presenter.onFadeTick(hwnd);
                return 0;
            }
            if (wParam == TIMER_RESIZE) {
                presenter.onResizeTick(hwnd);
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_DESTROY:
            // A child dies with its parent: unless this is our own teardown, the host window is
            // going away and the session must not stay "presented" over nothing.
            if (!presenter.destroying()) {
                Core::instance().hostWindowClosing();
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK CardProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Presenter &presenter = Core::instance().presenter();
    switch (msg) {
        case WM_PAINT:
            presenter.paintCard(hwnd);
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                Core::instance().requestUserDismiss();
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK SpinnerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Presenter &presenter = Core::instance().presenter();
    switch (msg) {
        case WM_TIMER:
            if (wParam == TIMER_SPIN) {
                presenter.onSpinnerTick(hwnd);
                return 0;
            }
            break;
        case WM_PAINT:
            presenter.paintSpinner(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK StandaloneProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            Core::instance().presenter().onStandaloneResized();
            return 0;
        case WM_ERASEBKGND: {
            // The window shows before the WebView2 controller exists: paint the card colour
            // until the webview covers the client area, never a blank or stale surface.
            uint32_t argb = Core::instance().presenter().cardArgb();
            HDC dc = reinterpret_cast<HDC>(wParam);
            RECT client;
            GetClientRect(hwnd, &client);
            HBRUSH brush = CreateSolidBrush(RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF));
            FillRect(dc, &client, brush);
            DeleteObject(brush);
            return 1;
        }
        case WM_CLOSE:
            // The session decides; teardown destroys the window when it agrees.
            Core::instance().requestUserDismiss();
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                Core::instance().requestUserDismiss();
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// -- Presenter ------------------------------------------------------------------------------

Presenter::Presenter(Core &core) : core_(core) {}

Presenter::~Presenter() {}

void Presenter::registerClasses() {
    if (classesRegistered_) {
        return;
    }
    struct ClassSpec {
        const wchar_t *name;
        WNDPROC proc;
        UINT style;
    };
    const ClassSpec classes[] = {
        {kClassBackdrop, BackdropProc, 0},
        {kClassCard, CardProc, CS_HREDRAW | CS_VREDRAW},
        {kClassSpinner, SpinnerProc, 0},
        {kClassStandalone, StandaloneProc, CS_HREDRAW | CS_VREDRAW},
    };
    for (const ClassSpec &spec : classes) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = spec.style;
        wc.lpfnWndProc = spec.proc;
        wc.hInstance = core_.moduleInstance();
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = spec.name;
        RegisterClassExW(&wc);
    }
    classesRegistered_ = true;
}

bool Presenter::isLive() const {
    if (!live_ || hidden_) {
        return false;
    }
    HWND window = standalone_ != nullptr ? standalone_ : host_;
    return window == nullptr || IsWindow(window);
}

HWND Presenter::dialogOwner() const {
    return standalone_ != nullptr ? standalone_ : host_;
}

HWND Presenter::webViewParent() const {
    return card_ != nullptr ? card_ : standalone_;
}

Presenter::Metrics Presenter::computeMetrics(int heightOverride) const {
    Metrics m = {};
    GetClientRect(host_, &m.client);
    m.scale = dpiScale(host_);
    double clientW = m.client.right - m.client.left;
    double clientH = m.client.bottom - m.client.top;
    CardGeometry g = resolveCardGeometry(config_, clientW / m.scale, clientH / m.scale);
    int w = static_cast<int>(std::floor(g.width * m.scale));
    int h = heightOverride >= 0 ? heightOverride
                                : static_cast<int>(std::floor((expanded_ ? g.expandedHeight : g.restingHeight) * m.scale));
    int x = static_cast<int>((clientW - w) / 2);
    int y = static_cast<int>((clientH - h) / 2);
    m.card = {x, y, x + w, y + h};
    return m;
}

RECT Presenter::webViewBounds() const {
    RECT rc = {};
    if (standalone_ != nullptr) {
        GetClientRect(standalone_, &rc);
    } else if (card_ != nullptr) {
        GetClientRect(card_, &rc);
    }
    return rc;
}

// The layered backdrop composites over its siblings' GDI output regardless of z-order, so the
// card's rect is cut out of it: the card is never dimmed and never occluded.
void Presenter::applyBackdropRegion(const Metrics &m) {
    if (backdrop_ == nullptr || card_ == nullptr) {
        return;
    }
    int clientW = m.client.right - m.client.left;
    int clientH = m.client.bottom - m.client.top;
    int radius = static_cast<int>(kCornerRadiusPt * m.scale);
    HRGN region = CreateRectRgn(0, 0, clientW, clientH);
    HRGN hole = CreateRoundRectRgn(m.card.left, m.card.top, m.card.right + 1, m.card.bottom + 1, radius, radius);
    CombineRgn(region, region, hole, RGN_DIFF);
    DeleteObject(hole);
    SetWindowRgn(backdrop_, region, TRUE);
}

// Moves and rounds the card, re-cuts the backdrop and centres the spinner; the WebView2 controller
// follows through applyBounds, so the page and its state stay.
void Presenter::applyCardRect(const Metrics &m) {
    int w = m.card.right - m.card.left;
    int h = m.card.bottom - m.card.top;
    int radius = static_cast<int>(kCornerRadiusPt * m.scale);
    MoveWindow(card_, m.card.left, m.card.top, w, h, TRUE);
    SetWindowRgn(card_, CreateRoundRectRgn(0, 0, w + 1, h + 1, radius, radius), TRUE);
    if (spinner_ != nullptr) {
        int spin = static_cast<int>(kSpinnerSizePt * m.scale);
        MoveWindow(spinner_, (w - spin) / 2, (h - spin) / 2, spin, spin, TRUE);
    }
    applyBackdropRegion(m);
    lastCard_ = m.card;
    webview::applyBounds();
}

// The standalone window: the card within the work area of its monitor, centred on the window's
// current centre (or on the monitor when it is first shown).
RECT Presenter::standaloneFrame(bool keepCenter) const {
    HMONITOR monitor = keepCenter && standalone_ != nullptr ? MonitorFromWindow(standalone_, MONITOR_DEFAULTTONEAREST)
                                                           : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    RECT work = info.rcWork;
    double scale = standalone_ != nullptr ? dpiScale(standalone_) : dpiScale(nullptr);
    const DWORD style = WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX;
    RECT chrome = {};
    const UINT dpi = static_cast<UINT>(std::lround(scale * 96.0));
    AdjustWindowRectExForDpi(&chrome, style, FALSE, 0, dpi);
    const int chromeWidth = chrome.right - chrome.left;
    const int chromeHeight = chrome.bottom - chrome.top;
    CardGeometry g = resolveCardGeometry(config_, (work.right - work.left - chromeWidth) / scale,
                                         (work.bottom - work.top - chromeHeight) / scale);
    RECT frame = {0, 0, static_cast<int>(g.width * scale),
                  static_cast<int>((expanded_ ? g.expandedHeight : g.restingHeight) * scale)};
    AdjustWindowRectExForDpi(&frame, style, FALSE, 0, dpi);
    int fw = frame.right - frame.left;
    int fh = frame.bottom - frame.top;
    int cx = (work.left + work.right) / 2;
    int cy = (work.top + work.bottom) / 2;
    if (keepCenter && standalone_ != nullptr) {
        RECT current;
        GetWindowRect(standalone_, &current);
        cx = (current.left + current.right) / 2;
        cy = (current.top + current.bottom) / 2;
    }
    int x = std::max<int>(work.left, std::min<int>(cx - fw / 2, work.right - fw));
    int y = std::max<int>(work.top, std::min<int>(cy - fh / 2, work.bottom - fh));
    return RECT{x, y, x + fw, y + fh};
}

bool Presenter::presentAttached(HWND host, const SurfaceConfig &config, uint32_t cardArgb) {
    teardown();
    if (host == nullptr || !IsWindow(host)) {
        return false;
    }
    registerClasses();
    host_ = host;
    previousFocus_ = GetFocus();
    config_ = config;
    cardArgb_ = cardArgb;
    dark_ = cardArgb == theme::kDarkBackgroundArgb;
    expanded_ = false;
    animating_ = false;
    hidden_ = false;

    // Child overlays need the host to clip them out of its own drawing. Only the one bit is
    // added, and only that bit is removed again: the game may change its style meanwhile.
    LONG_PTR style = GetWindowLongPtrW(host_, GWL_STYLE);
    if ((style & WS_CLIPCHILDREN) == 0) {
        SetWindowLongPtrW(host_, GWL_STYLE, style | WS_CLIPCHILDREN);
        hostStyleModified_ = true;
    }

    Metrics m = computeMetrics();
    int clientW = m.client.right - m.client.left;
    int clientH = m.client.bottom - m.client.top;
    HINSTANCE module = core_.moduleInstance();
    int w = m.card.right - m.card.left;
    int h = m.card.bottom - m.card.top;
    int spin = static_cast<int>(kSpinnerSizePt * m.scale);

    // A layered child window needs Windows 8 in the executable's manifest; without it, or out of
    // window resources, creation fails and the open falls back to the standalone window.
    backdrop_ = CreateWindowExW(WS_EX_LAYERED, kClassBackdrop, L"", WS_CHILD | WS_VISIBLE, 0, 0, clientW, clientH,
                                host_, nullptr, module, nullptr);
    card_ = backdrop_ != nullptr ? CreateWindowExW(0, kClassCard, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, m.card.left,
                                                   m.card.top, w, h, host_, nullptr, module, nullptr)
                                 : nullptr;
    spinner_ = card_ != nullptr ? CreateWindowExW(0, kClassSpinner, L"", WS_CHILD, (w - spin) / 2, (h - spin) / 2, spin, spin,
                                                  card_, nullptr, module, nullptr)
                                : nullptr;
    if (backdrop_ == nullptr || card_ == nullptr || spinner_ == nullptr) {
        debugLog("attached card windows could not be created (error %lu)", GetLastError());
        live_ = true;
        teardown();
        return false;
    }
    backdropAlpha_ = 0;
    SetLayeredWindowAttributes(backdrop_, 0, 0, LWA_ALPHA);
    if (animationsEnabled()) {
        SetTimer(backdrop_, TIMER_FADE, 16, nullptr);
    } else {
        backdropAlpha_ = kBackdropTargetAlpha;
        SetLayeredWindowAttributes(backdrop_, 0, static_cast<BYTE>(backdropAlpha_), LWA_ALPHA);
    }
    SetTimer(backdrop_, TIMER_LAYOUT, 250, nullptr);
    int radius = static_cast<int>(kCornerRadiusPt * m.scale);
    SetWindowRgn(card_, CreateRoundRectRgn(0, 0, w + 1, h + 1, radius, radius), TRUE);

    // The overlay must sit above any pre-existing child windows of the host. A bare game window has
    // none, so a freshly created child was already on top there; but an embedding host (or this
    // sample, whose controls live in the same window) does have children, and the card would land
    // below them and let them intercept the mouse. Raise the card to the top of the sibling z-order,
    // then place the dim immediately beneath it.
    SetWindowPos(card_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(backdrop_, card_, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    applyBackdropRegion(m);
    lastClientWidth_ = clientW;
    lastClientHeight_ = clientH;
    lastCard_ = m.card;
    live_ = true;
    // Keyboard input belongs to the checkout from this moment, not once the asynchronous
    // WebView2 controller has been created and moved focus; the game's focus comes back on hide.
    SetFocus(card_);
    setLoading(true);
    return true;
}

bool Presenter::presentStandalone(const SurfaceConfig &config, uint32_t cardArgb) {
    teardown();
    registerClasses();
    config_ = config;
    cardArgb_ = cardArgb;
    dark_ = cardArgb == theme::kDarkBackgroundArgb;
    expanded_ = false;
    animating_ = false;
    hidden_ = false;

    RECT frame = standaloneFrame(false);
    standalone_ = CreateWindowExW(0, kClassStandalone, L"Stash Checkout", WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
                                  frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top, nullptr,
                                  nullptr, core_.moduleInstance(), nullptr);
    if (standalone_ == nullptr) {
        debugLog("standalone checkout window could not be created (error %lu)", GetLastError());
        return false;
    }
    if (!config.allowDismiss) {
        EnableMenuItem(GetSystemMenu(standalone_, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
    }
    RECT client;
    GetClientRect(standalone_, &client);
    double scale = dpiScale(standalone_);
    int spin = static_cast<int>(kSpinnerSizePt * scale);
    spinner_ = CreateWindowExW(0, kClassSpinner, L"", WS_CHILD, (client.right - spin) / 2, (client.bottom - spin) / 2, spin, spin,
                               standalone_, nullptr, core_.moduleInstance(), nullptr);
    if (spinner_ == nullptr) {
        debugLog("checkout spinner could not be created (error %lu)", GetLastError());
        live_ = true;
        teardown();
        return false;
    }
    previousFocus_ = GetFocus();
    if (previousFocus_ == nullptr) {
        previousFocus_ = GetForegroundWindow();
    }
    ShowWindow(standalone_, SW_SHOW);
    SetForegroundWindow(standalone_);
    live_ = true;
    setLoading(true);
    return true;
}

void Presenter::pageUrlChanged(const std::string &url) {
    if (standalone_ == nullptr) {
        return;
    }
    std::string host = url::scheme(url) == "https" ? url::host(url) : std::string();
    SetWindowTextW(standalone_, widen(host.empty() ? std::string("Stash Checkout") : host).c_str());
}

void Presenter::setExpanded(bool expanded) {
    if (!live_ || hidden_ || expanded_ == expanded) {
        return;
    }
    expanded_ = expanded;
    if (standalone_ != nullptr) {
        RECT frame = standaloneFrame(true);
        SetWindowPos(standalone_, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    if (card_ == nullptr || host_ == nullptr) {
        return;
    }
    Metrics target = computeMetrics();
    int targetHeight = target.card.bottom - target.card.top;
    if (!animationsEnabled()) {
        animating_ = false;
        applyCardRect(target);
        return;
    }
    animFromHeight_ = lastCard_.bottom - lastCard_.top;
    animToHeight_ = targetHeight;
    animStart_ = GetTickCount();
    animating_ = true;
    SetTimer(backdrop_, TIMER_RESIZE, 16, nullptr);
}

void Presenter::onResizeTick(HWND hwnd) {
    if (!animating_ || card_ == nullptr || host_ == nullptr) {
        KillTimer(hwnd, TIMER_RESIZE);
        animating_ = false;
        return;
    }
    double t = static_cast<double>(GetTickCount() - animStart_) / kResizeMs;
    if (t >= 1.0) {
        KillTimer(hwnd, TIMER_RESIZE);
        animating_ = false;
        applyCardRect(computeMetrics());
        return;
    }
    // Ease in and out, like the macOS card.
    double eased = t < 0.5 ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2) / 2;
    int height = animFromHeight_ + static_cast<int>((animToHeight_ - animFromHeight_) * eased);
    applyCardRect(computeMetrics(height));
}

void Presenter::setLoading(bool loading) {
    if (spinner_ == nullptr) {
        return;
    }
    if (loading) {
        ShowWindow(spinner_, SW_SHOWNA);
        SetTimer(spinner_, TIMER_SPIN, 33, nullptr);
    } else {
        KillTimer(spinner_, TIMER_SPIN);
        ShowWindow(spinner_, SW_HIDE);
    }
}

// Host-resize tracking. Recomputes the card from the live client rect and re-cuts the backdrop;
// the WebView2 bounds follow when the card rect changed (the exclusive-to-borderless switch
// changes size and DPI at once).
bool Presenter::layout() {
    if (!live_ || hidden_ || host_ == nullptr || card_ == nullptr) {
        return false;
    }
    if (!IsWindow(host_)) {
        // Game window is gone (app closing): drop the surface silently.
        core_.resetPresentationState();
        return false;
    }
    // Keep the overlay above the host's other children even if something reordered them after present.
    SetWindowPos(card_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(backdrop_, card_, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (animating_) {
        return false;
    }
    Metrics m = computeMetrics();
    int clientW = m.client.right - m.client.left;
    int clientH = m.client.bottom - m.client.top;
    webview::applyBounds();
    if (clientW == lastClientWidth_ && clientH == lastClientHeight_ && EqualRect(&m.card, &lastCard_)) {
        return false;
    }
    lastClientWidth_ = clientW;
    lastClientHeight_ = clientH;
    MoveWindow(backdrop_, 0, 0, clientW, clientH, TRUE);
    applyCardRect(m);
    InvalidateRect(card_, nullptr, TRUE);
    return true;
}

void Presenter::onStandaloneResized() {
    if (standalone_ == nullptr) {
        return;
    }
    RECT client;
    GetClientRect(standalone_, &client);
    if (spinner_ != nullptr) {
        int spin = static_cast<int>(kSpinnerSizePt * dpiScale(standalone_));
        MoveWindow(spinner_, (client.right - spin) / 2, (client.bottom - spin) / 2, spin, spin, TRUE);
    }
    webview::applyBounds();
}

void Presenter::hide() {
    // Idempotent: closeSurface hides at once and the deferred teardown hides again; the focus
    // restored by the first call must not be moved a second time.
    if (!live_ || hidden_) {
        return;
    }
    hidden_ = true;
    if (backdrop_ != nullptr) {
        KillTimer(backdrop_, TIMER_LAYOUT);
        KillTimer(backdrop_, TIMER_FADE);
        ShowWindow(backdrop_, SW_HIDE);
    }
    if (spinner_ != nullptr) {
        KillTimer(spinner_, TIMER_SPIN);
    }
    if (card_ != nullptr) {
        ShowWindow(card_, SW_HIDE);
    }
    bool standalone = standalone_ != nullptr;
    if (standalone) {
        ShowWindow(standalone_, SW_HIDE);
    }
    // Give focus (and keyboard input) back to whatever had it before the overlay, else the host;
    // after the standalone window, the window that was in front before it.
    HWND focusTarget = (previousFocus_ != nullptr && IsWindow(previousFocus_)) ? previousFocus_ : host_;
    previousFocus_ = nullptr;
    if (focusTarget != nullptr && IsWindow(focusTarget)) {
        if (standalone) {
            SetForegroundWindow(GetAncestor(focusTarget, GA_ROOT));
            SetFocus(focusTarget);
        } else {
            SetFocus(focusTarget);
        }
    }
    if (host_ != nullptr && IsWindow(host_)) {
        InvalidateRect(host_, nullptr, TRUE);
    }
}

void Presenter::destroyWindows() {
    destroying_ = true;
    if (spinner_ != nullptr) {
        KillTimer(spinner_, TIMER_SPIN);
        DestroyWindow(spinner_);
        spinner_ = nullptr;
    }
    if (card_ != nullptr) {
        DestroyWindow(card_);
        card_ = nullptr;
    }
    if (backdrop_ != nullptr) {
        KillTimer(backdrop_, TIMER_LAYOUT);
        KillTimer(backdrop_, TIMER_FADE);
        KillTimer(backdrop_, TIMER_RESIZE);
        DestroyWindow(backdrop_);
        backdrop_ = nullptr;
    }
    if (standalone_ != nullptr) {
        DestroyWindow(standalone_);
        standalone_ = nullptr;
    }
    destroying_ = false;
}

void Presenter::teardown() {
    if (!live_) {
        return;
    }
    hide();
    destroyWindows();
    if (host_ != nullptr && hostStyleModified_ && IsWindow(host_)) {
        LONG_PTR style = GetWindowLongPtrW(host_, GWL_STYLE);
        SetWindowLongPtrW(host_, GWL_STYLE, style & ~static_cast<LONG_PTR>(WS_CLIPCHILDREN));
    }
    hostStyleModified_ = false;
    host_ = nullptr;
    previousFocus_ = nullptr;
    live_ = false;
    hidden_ = false;
    expanded_ = false;
    animating_ = false;
}

// -- Painting -------------------------------------------------------------------------------

void Presenter::onFadeTick(HWND hwnd) {
    backdropAlpha_ += 20;
    if (backdropAlpha_ >= kBackdropTargetAlpha) {
        backdropAlpha_ = kBackdropTargetAlpha;
        KillTimer(hwnd, TIMER_FADE);
    }
    SetLayeredWindowAttributes(hwnd, 0, static_cast<BYTE>(backdropAlpha_), LWA_ALPHA);
}

void Presenter::onSpinnerTick(HWND hwnd) {
    spinnerAngle_ = (spinnerAngle_ + 18) % 360;
    InvalidateRect(hwnd, nullptr, FALSE);
    // The WebView2 widget window appears asynchronously on top of its siblings; keep the
    // spinner visible until the page loads.
    SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Presenter::paintCard(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HBRUSH bg = CreateSolidBrush(colorFromArgb(cardArgb_));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    EndPaint(hwnd, &ps);
}

void Presenter::paintSpinner(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HBRUSH bg = CreateSolidBrush(colorFromArgb(cardArgb_));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    int cx = (rc.right - rc.left) / 2;
    int cy = (rc.bottom - rc.top) / 2;
    int radius = (cx < cy ? cx : cy) - 4;
    double scale = dpiScale(hwnd);
    int penWidth = static_cast<int>(3 * scale) < 2 ? 2 : static_cast<int>(3 * scale);
    HPEN pen = CreatePen(PS_SOLID, penWidth, dark_ ? RGB(255, 255, 255) : RGB(64, 64, 64));
    HGDIOBJ oldPen = SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    double a0 = spinnerAngle_ * 3.14159265 / 180.0;
    double a1 = a0 + 4.7;
    Arc(dc, cx - radius, cy - radius, cx + radius, cy + radius, cx + static_cast<int>(radius * std::cos(a1)),
        cy - static_cast<int>(radius * std::sin(a1)), cx + static_cast<int>(radius * std::cos(a0)),
        cy - static_cast<int>(radius * std::sin(a0)));
    SelectObject(dc, oldPen);
    DeleteObject(pen);
    EndPaint(hwnd, &ps);
}

}  // namespace win
}  // namespace desktop
}  // namespace stash
