#ifdef _WIN32
#include "main_window.h"
#include "logger.h"
#include "version.h"

#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace beacon {

namespace {

constexpr UINT_PTR kTimerAnimId = 1;
constexpr UINT kTimerIntervalMs = 50; // 20 FPS smooth pulse & live updates

constexpr float kTopBarH = 48.0f;
constexpr float kFooterH = 38.0f;
constexpr float kPadX = 18.0f;
constexpr float kCardH = 66.0f;
constexpr float kCardGap = 8.0f;

// DWM attributes (defined explicitly for MinGW compatibility)
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaWindowCornerPreference = 33;
constexpr DWORD kDwmwaSystemBackdropType = 38;
constexpr DWORD kDwmwcpRound = 2;
constexpr DWORD kDwmsbtTransientWindow = 3; // Windows 11 Acrylic frosted glass

// Windows 10 SetWindowCompositionAttribute fallback
enum ACCENT_STATE {
    ACCENT_DISABLED = 0,
    ACCENT_ENABLE_BLURBEHIND = 3,
    ACCENT_ENABLE_ACRYLICBLURBEHIND = 4,
};

struct ACCENT_POLICY {
    int AccentState;
    int AccentFlags;
    DWORD GradientColor; // AABBGGRR
    int AnimationId;
};

struct WINDOWCOMPOSITIONATTRIBDATA {
    int Attrib;
    PVOID pvData;
    SIZE_T cbData;
};

using PFN_SetWindowCompositionAttribute = BOOL(WINAPI*)(HWND, WINDOWCOMPOSITIONATTRIBDATA*);
using PFN_GetDpiForWindow = UINT(WINAPI*)(HWND);

template <typename Fn>
inline Fn LoadProc(HMODULE mod, const char* name) {
    FARPROC p = GetProcAddress(mod, name);
    Fn fn = nullptr;
    std::memcpy(&fn, &p, sizeof(fn));
    return fn;
}

inline int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

inline D2D1_COLOR_F Rgba(uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) {
    return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

inline D2D1_RECT_F ToD2D(const float l, const float t, const float r, const float b) {
    return D2D1::RectF(l, t, r, b);
}

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

template <typename T>
void SafeRelease(T*& ptr) {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

struct Palette {
    D2D1_COLOR_F base_tint;
    D2D1_COLOR_F glow_cyan;
    D2D1_COLOR_F topbar_tint;
    D2D1_COLOR_F card_fill;
    D2D1_COLOR_F card_hover;
    D2D1_COLOR_F card_border;
    D2D1_COLOR_F card_hover_border;
    D2D1_COLOR_F specular;
    D2D1_COLOR_F control_fill;
    D2D1_COLOR_F control_hover;
    D2D1_COLOR_F control_border;
    D2D1_COLOR_F text_primary;
    D2D1_COLOR_F text_secondary;
    D2D1_COLOR_F text_muted;
    D2D1_COLOR_F accent;
    D2D1_COLOR_F accent_bright;
    D2D1_COLOR_F accent_fill;
    D2D1_COLOR_F emerald;
    D2D1_COLOR_F amber;
    D2D1_COLOR_F coral;
    D2D1_COLOR_F classic_blue;
    D2D1_COLOR_F dual_teal;
    D2D1_COLOR_F scrollbar_track;
    D2D1_COLOR_F scrollbar_thumb;
    D2D1_COLOR_F divider;
};

Palette MakePalette(bool dark) {
    Palette p{};
    if (dark) {
        // Obsidian Dark Glass
        p.base_tint         = Rgba(9, 16, 27, 0.72f);
        p.glow_cyan         = Rgba(6, 182, 212, 0.16f);
        p.topbar_tint       = Rgba(15, 25, 42, 0.42f);
        p.card_fill         = Rgba(255, 255, 255, 0.068f);
        p.card_hover        = Rgba(56, 189, 248, 0.125f);
        p.card_border       = Rgba(255, 255, 255, 0.13f);
        p.card_hover_border = Rgba(56, 189, 248, 0.48f);
        p.specular          = Rgba(255, 255, 255, 0.22f);
        p.control_fill      = Rgba(255, 255, 255, 0.085f);
        p.control_hover     = Rgba(255, 255, 255, 0.155f);
        p.control_border    = Rgba(255, 255, 255, 0.16f);
        p.text_primary      = Rgba(241, 245, 249, 1.0f);
        p.text_secondary    = Rgba(148, 163, 184, 1.0f);
        p.text_muted        = Rgba(100, 116, 139, 1.0f);
        p.accent            = Rgba(6, 182, 212, 1.0f);
        p.accent_bright     = Rgba(56, 189, 248, 1.0f);
        p.accent_fill       = Rgba(6, 182, 212, 0.22f);
        p.emerald           = Rgba(16, 185, 129, 1.0f);
        p.amber             = Rgba(245, 158, 11, 1.0f);
        p.coral             = Rgba(244, 63, 94, 1.0f);
        p.classic_blue      = Rgba(96, 165, 250, 1.0f);
        p.dual_teal         = Rgba(45, 212, 191, 1.0f);
        p.scrollbar_track   = Rgba(255, 255, 255, 0.06f);
        p.scrollbar_thumb   = Rgba(148, 163, 184, 0.42f);
        p.divider           = Rgba(255, 255, 255, 0.10f);
    } else {
        // Frosted Light Glass
        p.base_tint         = Rgba(238, 247, 254, 0.74f);
        p.glow_cyan         = Rgba(6, 182, 212, 0.13f);
        p.topbar_tint       = Rgba(255, 255, 255, 0.46f);
        p.card_fill         = Rgba(255, 255, 255, 0.62f);
        p.card_hover        = Rgba(255, 255, 255, 0.86f);
        p.card_border       = Rgba(14, 116, 144, 0.17f);
        p.card_hover_border = Rgba(6, 182, 212, 0.58f);
        p.specular          = Rgba(255, 255, 255, 0.92f);
        p.control_fill      = Rgba(255, 255, 255, 0.64f);
        p.control_hover     = Rgba(255, 255, 255, 0.90f);
        p.control_border    = Rgba(14, 116, 144, 0.22f);
        p.text_primary      = Rgba(15, 23, 42, 1.0f);
        p.text_secondary    = Rgba(71, 85, 105, 1.0f);
        p.text_muted        = Rgba(100, 116, 139, 1.0f);
        p.accent            = Rgba(8, 145, 178, 1.0f);
        p.accent_bright     = Rgba(2, 132, 199, 1.0f);
        p.accent_fill       = Rgba(6, 182, 212, 0.16f);
        p.emerald           = Rgba(5, 150, 105, 1.0f);
        p.amber             = Rgba(217, 119, 6, 1.0f);
        p.coral             = Rgba(225, 29, 72, 1.0f);
        p.classic_blue      = Rgba(37, 99, 235, 1.0f);
        p.dual_teal         = Rgba(13, 148, 136, 1.0f);
        p.scrollbar_track   = Rgba(15, 23, 42, 0.06f);
        p.scrollbar_thumb   = Rgba(71, 85, 105, 0.36f);
        p.divider           = Rgba(15, 23, 42, 0.09f);
    }
    return p;
}

} // namespace

MainWindow::MainWindow()
    : ble_scanner_(&store_),
      classic_scanner_(&store_) {}

MainWindow::~MainWindow() {
    StopScanning();
    DiscardRenderTarget();
    SafeRelease(fmt_title_);
    SafeRelease(fmt_subtitle_);
    SafeRelease(fmt_ui_);
    SafeRelease(fmt_ui_bold_);
    SafeRelease(fmt_device_name_);
    SafeRelease(fmt_device_unnamed_);
    SafeRelease(fmt_mono_);
    SafeRelease(fmt_small_);
    SafeRelease(fmt_small_bold_);
    SafeRelease(fmt_center_);
    SafeRelease(fmt_center_bold_);
    SafeRelease(fmt_center_small_);
    SafeRelease(dwrite_factory_);
    SafeRelease(d2d_factory_);
}

bool MainWindow::InitDeviceIndependentResources() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_factory_))) {
        return false;
    }
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dwrite_factory_)))) {
        return false;
    }

    auto make_fmt = [&](const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight,
                        DWRITE_FONT_STYLE style, DWRITE_TEXT_ALIGNMENT halign,
                        DWRITE_PARAGRAPH_ALIGNMENT valign, IDWriteTextFormat** out) {
        if (SUCCEEDED(dwrite_factory_->CreateTextFormat(
                family, nullptr, weight, style, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", out))) {
            (*out)->SetTextAlignment(halign);
            (*out)->SetParagraphAlignment(valign);
            (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            IDWriteInlineObject* ellipsis = nullptr;
            if (SUCCEEDED(dwrite_factory_->CreateEllipsisTrimmingSign(*out, &ellipsis))) {
                (*out)->SetTrimming(&trim, ellipsis);
                ellipsis->Release();
            }
        }
    };

    const wchar_t* ui_font = L"Segoe UI";
    const wchar_t* mono_font = L"Consolas";

    make_fmt(ui_font, 15.5f, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_title_);
    make_fmt(ui_font, 11.5f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_subtitle_);
    make_fmt(ui_font, 12.5f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_ui_);
    make_fmt(ui_font, 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_ui_bold_);
    make_fmt(ui_font, 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_device_name_);
    make_fmt(ui_font, 13.0f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_ITALIC,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_device_unnamed_);
    make_fmt(mono_font, 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_mono_);
    make_fmt(ui_font, 11.0f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_small_);
    make_fmt(ui_font, 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_small_bold_);
    make_fmt(ui_font, 12.5f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_center_);
    make_fmt(ui_font, 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_center_bold_);
    make_fmt(ui_font, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_FONT_STYLE_NORMAL,
             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, &fmt_center_small_);

    return fmt_title_ && fmt_ui_ && fmt_mono_;
}

bool MainWindow::EnsureRenderTarget() {
    if (rt_) return true;
    if (!hwnd_ || !d2d_factory_) return false;

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    UINT px_w = static_cast<UINT>(std::max<LONG>(1, rc.right - rc.left));
    UINT px_h = static_cast<UINT>(std::max<LONG>(1, rc.bottom - rc.top));

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        static_cast<float>(dpi_),
        static_cast<float>(dpi_));

    D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props =
        D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(px_w, px_h));

    HRESULT hr = d2d_factory_->CreateHwndRenderTarget(props, hwnd_props, &rt_);
    if (FAILED(hr) || !rt_) return false;

    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    rt_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &brush_);
    return brush_ != nullptr;
}

void MainWindow::DiscardRenderTarget() {
    SafeRelease(brush_);
    SafeRelease(rt_);
}

void MainWindow::ApplyGlassBackdrop() {
    if (!hwnd_) return;

    // 1. Extend DWM glass frame across entire client area
    MARGINS margins = {-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    // 2. Rounded Windows 11 corners
    DWORD corner = kDwmwcpRound;
    DwmSetWindowAttribute(hwnd_, kDwmwaWindowCornerPreference, &corner, sizeof(corner));

    // 3. Sync OS dark/light glass blur tint with app theme
    BOOL dark_mode = settings_.dark_theme ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, kDwmwaUseImmersiveDarkMode, &dark_mode, sizeof(dark_mode));

    // 4. Request Windows 11 Acrylic frosted glass backdrop
    DWORD backdrop = kDwmsbtTransientWindow;
    HRESULT hr = DwmSetWindowAttribute(hwnd_, kDwmwaSystemBackdropType, &backdrop, sizeof(backdrop));
    if (FAILED(hr)) {
        // 5. Windows 10 fallback via undocumented SetWindowCompositionAttribute
        HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
        if (hUser32) {
            auto fn = LoadProc<PFN_SetWindowCompositionAttribute>(hUser32, "SetWindowCompositionAttribute");
            if (fn) {
                ACCENT_POLICY policy{};
                policy.AccentState = ACCENT_ENABLE_ACRYLICBLURBEHIND;
                policy.AccentFlags = 2;
                // AABBGGRR subtle tint
                policy.GradientColor = settings_.dark_theme ? 0x991B1009u : 0x99FEF7EEu;
                WINDOWCOMPOSITIONATTRIBDATA data{19, &policy, sizeof(policy)};
                if (!fn(hwnd_, &data)) {
                    policy.AccentState = ACCENT_ENABLE_BLURBEHIND;
                    policy.GradientColor = 0;
                    fn(hwnd_, &data);
                }
            }
        }
    }
}

void MainWindow::UpdateDpi(UINT new_dpi) {
    if (new_dpi == 0) new_dpi = 96;
    dpi_ = new_dpi;
    if (rt_) {
        rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
    }
}

bool MainWindow::Create(HINSTANCE hinst, int nCmdShow) {
    hinst_ = hinst;
    settings_ = LoadSettingsFromDisk();

    if (!InitDeviceIndependentResources()) {
        return false;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProcStatic;
    wc.hInstance = hinst;
    wc.hIcon = LoadIconW(hinst, MAKEINTRESOURCEW(101));
    wc.hIconSm = LoadIconW(hinst, MAKEINTRESOURCEW(101));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"BeaconGlassWindowClass";
    RegisterClassExW(&wc);

    // Query primary monitor DPI for initial window size
    HDC hdc = GetDC(nullptr);
    dpi_ = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);

    int init_w = MulDiv(700, static_cast<int>(dpi_), 96);
    int init_h = MulDiv(580, static_cast<int>(dpi_), 96);
    int scr_w = GetSystemMetrics(SM_CXSCREEN);
    int scr_h = GetSystemMetrics(SM_CYSCREEN);
    int pos_x = std::max(0, (scr_w - init_w) / 2);
    int pos_y = std::max(0, (scr_h - init_h) / 2);

    hwnd_ = CreateWindowExW(
        WS_EX_APPWINDOW,
        wc.lpszClassName,
        L"Beacon - Bluetooth Tracker",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU,
        pos_x, pos_y, init_w, init_h,
        nullptr, nullptr, hinst, this);

    if (!hwnd_) return false;

    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        auto fn_dpi = LoadProc<PFN_GetDpiForWindow>(hUser32, "GetDpiForWindow");
        if (fn_dpi) {
            UINT w_dpi = fn_dpi(hwnd_);
            if (w_dpi > 0) dpi_ = w_dpi;
        }
    }

    ApplyGlassBackdrop();

    // Force frame recalculation so WM_NCCALCSIZE removes standard titlebar
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);

    // Auto-start Bluetooth scanning on launch!
    StartScanning();
    SetTimer(hwnd_, kTimerAnimId, kTimerIntervalMs, nullptr);
    return true;
}

int MainWindow::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void MainWindow::StartScanning() {
    if (scanning_) return;
    scanning_ = true;
    ble_scanner_.Start();
    classic_scanner_.Start();
    LogInfo("Scanning started (BLE + Classic)");
}

void MainWindow::StopScanning() {
    if (!scanning_) return;
    scanning_ = false;
    ble_scanner_.Stop();
    classic_scanner_.Stop();
    LogInfo("Scanning stopped");
}

void MainWindow::RefreshDeviceSnapshot() {
    visible_devices_ = store_.Query(search_text_, settings_.hide_unnamed, settings_.sort_mode);
    stats_ = store_.Stats();
    last_store_revision_ = store_.Revision();
    content_height_ = visible_devices_.empty()
        ? 0.0f
        : static_cast<float>(visible_devices_.size()) * (kCardH + kCardGap) - kCardGap;
    ClampScroll();
}

void MainWindow::ClampScroll() {
    float view_h = std::max(1.0f, rc_list_area_.Height());
    float max_scroll = std::max(0.0f, content_height_ - view_h);
    scroll_y_ = std::clamp(scroll_y_, 0.0f, max_scroll);
}

void MainWindow::CopyMacToClipboard(uint64_t address, const std::string& mac) {
    if (!OpenClipboard(hwnd_)) return;
    EmptyClipboard();
    std::wstring wmac = Utf8ToWide(mac);
    size_t bytes = (wmac.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* dst = GlobalLock(hMem);
        if (dst) {
            std::memcpy(dst, wmac.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();

    copied_address_ = address;
    copied_until_ms_ = NowMs() + 1500;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::ComputeLayout(float w, float h) {
    client_w_ = w;
    client_h_ = h;

    rc_topbar_ = {0, 0, w, kTopBarH};

    // Top-right controls: [Dark/Light pill] [Min] [Close]
    float btn_y = 10.0f;
    float btn_h = 28.0f;
    rc_close_btn_ = {w - 14.0f - 28.0f, btn_y, w - 14.0f, btn_y + btn_h};
    rc_min_btn_   = {rc_close_btn_.l - 6.0f - 28.0f, btn_y, rc_close_btn_.l - 6.0f, btn_y + btn_h};
    rc_theme_btn_ = {rc_min_btn_.l - 10.0f - 86.0f, btn_y, rc_min_btn_.l - 10.0f, btn_y + btn_h};

    // Control strip Row 1: [Scan / Stop] [Search input]
    float row1_y = kTopBarH + 12.0f;
    float row1_h = 34.0f;
    rc_scan_btn_   = {kPadX, row1_y, kPadX + 112.0f, row1_y + row1_h};
    rc_search_box_ = {rc_scan_btn_.r + 10.0f, row1_y, w - kPadX, row1_y + row1_h};
    rc_search_clear_ = {rc_search_box_.r - 28.0f, row1_y + 3.0f, rc_search_box_.r - 4.0f, row1_y + row1_h - 3.0f};

    // Control strip Row 2: [Hide Unnamed] [Sort: ...]       [Clear]
    float row2_y = row1_y + row1_h + 9.0f;
    float row2_h = 28.0f;
    rc_hide_unnamed_ = {kPadX, row2_y, kPadX + 126.0f, row2_y + row2_h};
    rc_sort_btn_     = {rc_hide_unnamed_.r + 8.0f, row2_y, rc_hide_unnamed_.r + 8.0f + 116.0f, row2_y + row2_h};
    rc_clear_btn_    = {w - kPadX - 72.0f, row2_y, w - kPadX, row2_y + row2_h};

    // Scrollable device list area
    float list_top = row2_y + row2_h + 12.0f;
    float list_bottom = h - kFooterH - 6.0f;
    rc_list_area_ = {kPadX, list_top, w - kPadX, std::max(list_top + 40.0f, list_bottom)};

    // Scrollbar on right edge of list area
    rc_scrollbar_track_ = {w - 11.0f, list_top + 2.0f, w - 5.0f, rc_list_area_.b - 2.0f};
    float view_h = rc_list_area_.Height();
    if (content_height_ > view_h + 1.0f) {
        float track_h = rc_scrollbar_track_.Height();
        float thumb_h = std::max(28.0f, track_h * (view_h / content_height_));
        float max_scroll = content_height_ - view_h;
        float frac = (max_scroll > 0.0f) ? (scroll_y_ / max_scroll) : 0.0f;
        float thumb_y = rc_scrollbar_track_.t + frac * (track_h - thumb_h);
        rc_scrollbar_thumb_ = {rc_scrollbar_track_.l, thumb_y, rc_scrollbar_track_.r, thumb_y + thumb_h};
    } else {
        rc_scrollbar_thumb_ = {0, 0, 0, 0};
    }

    // Footer
    rc_footer_ = {0, h - kFooterH, w, h};
    rc_version_btn_ = {w - kPadX - 96.0f, h - kFooterH + 7.0f, w - kPadX, h - 7.0f};
}

MainWindow::HitResult MainWindow::HitTest(float x, float y) const {
    if (rc_close_btn_.Contains(x, y)) return {HitKind::kClose, -1};
    if (rc_min_btn_.Contains(x, y)) return {HitKind::kMinimize, -1};
    if (rc_theme_btn_.Contains(x, y)) return {HitKind::kThemeToggle, -1};
    if (rc_scan_btn_.Contains(x, y)) return {HitKind::kScanToggle, -1};
    if (!search_text_.empty() && rc_search_clear_.Contains(x, y)) return {HitKind::kSearchClear, -1};
    if (rc_search_box_.Contains(x, y)) return {HitKind::kSearchBox, -1};
    if (rc_hide_unnamed_.Contains(x, y)) return {HitKind::kHideUnnamed, -1};
    if (rc_sort_btn_.Contains(x, y)) return {HitKind::kSortCycle, -1};
    if (rc_clear_btn_.Contains(x, y)) return {HitKind::kClearDevices, -1};
    if (rc_version_btn_.Contains(x, y)) return {HitKind::kVersionLink, -1};

    if (rc_scrollbar_thumb_.Height() > 0.0f) {
        RectF expanded_thumb = {rc_scrollbar_thumb_.l - 4.0f, rc_scrollbar_thumb_.t,
                                rc_scrollbar_thumb_.r + 4.0f, rc_scrollbar_thumb_.b};
        if (expanded_thumb.Contains(x, y)) return {HitKind::kScrollbarThumb, -1};
        RectF expanded_track = {rc_scrollbar_track_.l - 4.0f, rc_scrollbar_track_.t,
                                rc_scrollbar_track_.r + 4.0f, rc_scrollbar_track_.b};
        if (expanded_track.Contains(x, y)) return {HitKind::kScrollbarTrack, -1};
    }

    if (rc_list_area_.Contains(x, y)) {
        float rel_y = (y - rc_list_area_.t) + scroll_y_;
        float stride = kCardH + kCardGap;
        int idx = static_cast<int>(rel_y / stride);
        if (idx >= 0 && idx < static_cast<int>(visible_devices_.size())) {
            float card_top = rc_list_area_.t + idx * stride - scroll_y_;
            float card_bot = card_top + kCardH;
            if (y >= card_top && y <= card_bot) {
                float card_r = rc_list_area_.r - (content_height_ > rc_list_area_.Height() ? 4.0f : 0.0f);
                RectF copy_rc = {card_r - 12.0f - 86.0f, card_top + 17.0f, card_r - 12.0f, card_top + 49.0f};
                if (copy_rc.Contains(x, y)) {
                    return {HitKind::kCopyMac, idx};
                }
                RectF mac_rc = {rc_list_area_.l + 76.0f, card_top + 34.0f, copy_rc.l - 12.0f, card_bot - 6.0f};
                if (mac_rc.Contains(x, y)) {
                    return {HitKind::kMacText, idx};
                }
            }
        }
    }

    return {HitKind::kNone, -1};
}

void MainWindow::DrawGlassCard(const RectF& rc, float radius, D2D1_COLOR_F fill,
                               D2D1_COLOR_F border, D2D1_COLOR_F specular) {
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(ToD2D(rc.l, rc.t, rc.r, rc.b), radius, radius);
    brush_->SetColor(fill);
    rt_->FillRoundedRectangle(rr, brush_);

    brush_->SetColor(border);
    rt_->DrawRoundedRectangle(rr, brush_, 1.0f);

    // 1px luminous inner top specular edge for authentic frosted-glass depth
    if (rc.Width() > radius * 2.0f + 4.0f) {
        brush_->SetColor(specular);
        rt_->DrawLine(
            D2D1::Point2F(rc.l + radius * 0.85f, rc.t + 1.0f),
            D2D1::Point2F(rc.r - radius * 0.85f, rc.t + 1.0f),
            brush_, 1.0f);
    }
}

void MainWindow::DrawRadarIcon(float cx, float cy, float radius, float pulse_phase, bool active) {
    D2D1_COLOR_F cyan = settings_.dark_theme ? Rgba(56, 189, 248, 1.0f) : Rgba(8, 145, 178, 1.0f);

    if (active) {
        // Animated expanding radar ring
        float p = std::fmod(pulse_phase, 1.0f);
        float ring_r = radius * (0.45f + 0.75f * p);
        float alpha = (1.0f - p) * 0.70f;
        brush_->SetColor(D2D1::ColorF(cyan.r, cyan.g, cyan.b, alpha));
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), ring_r, ring_r), brush_, 1.5f);
    }

    // Soft outer glow halo
    brush_->SetColor(D2D1::ColorF(cyan.r, cyan.g, cyan.b, 0.22f));
    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius * 0.72f, radius * 0.72f), brush_);

    // Core dot
    brush_->SetColor(cyan);
    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius * 0.36f, radius * 0.36f), brush_);
}

void MainWindow::DrawThemeIcon(float cx, float cy, float r, bool is_dark, D2D1_COLOR_F color) {
    brush_->SetColor(color);
    if (is_dark) {
        // Crisp crescent moon (drawn with circle + rays? No: show Sun when in dark mode? Actually show Moon for Dark, Sun for Light!)
        // Draw crescent moon via two arcs or circle + subtle star dot
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.85f, r * 0.85f), brush_, 1.6f);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.22f, cy), r * 0.55f, r * 0.55f), brush_);
    } else {
        // Crisp vector Sun
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.48f, r * 0.48f), brush_);
        for (int i = 0; i < 8; ++i) {
            float ang = i * 0.78539816f;
            float x0 = cx + std::cos(ang) * (r * 0.72f);
            float y0 = cy + std::sin(ang) * (r * 0.72f);
            float x1 = cx + std::cos(ang) * (r * 1.05f);
            float y1 = cy + std::sin(ang) * (r * 1.05f);
            rt_->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), brush_, 1.4f);
        }
    }
}

void MainWindow::DrawSignalBars(float x, float y, int bars, bool has_rssi, D2D1_COLOR_F muted_col) {
    Palette pal = MakePalette(settings_.dark_theme);
    D2D1_COLOR_F active_col = pal.coral;
    if (bars >= 4) active_col = pal.emerald;
    else if (bars == 3) active_col = pal.accent_bright;
    else if (bars == 2) active_col = pal.amber;

    const float bar_w = 5.0f;
    const float gap = 3.5f;
    const float max_h = 20.0f;
    const float heights[4] = {6.0f, 10.5f, 15.0f, 20.0f};

    for (int i = 0; i < 4; ++i) {
        float bx = x + i * (bar_w + gap);
        float bh = heights[i];
        float by = y + (max_h - bh);
        bool lit = has_rssi && (i < bars);
        brush_->SetColor(lit ? active_col : D2D1::ColorF(muted_col.r, muted_col.g, muted_col.b, 0.28f));
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(ToD2D(bx, by, bx + bar_w, by + bh), 2.0f, 2.0f), brush_);
    }
}

void MainWindow::DrawHeart(float cx, float cy, float s, D2D1_COLOR_F color) {
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(d2d_factory_->CreatePathGeometry(&geo)) || !geo) return;
    ID2D1GeometrySink* sink = nullptr;
    if (SUCCEEDED(geo->Open(&sink)) && sink) {
        sink->BeginFigure(D2D1::Point2F(cx, cy + s * 0.42f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - s * 0.65f, cy - s * 0.02f),
            D2D1::Point2F(cx - s * 0.55f, cy - s * 0.55f),
            D2D1::Point2F(cx, cy - s * 0.16f)));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + s * 0.55f, cy - s * 0.55f),
            D2D1::Point2F(cx + s * 0.65f, cy - s * 0.02f),
            D2D1::Point2F(cx, cy + s * 0.42f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        sink->Release();
        brush_->SetColor(color);
        rt_->FillGeometry(geo, brush_);
    }
    geo->Release();
}

void MainWindow::DrawTextUtf8(const std::string& text, IDWriteTextFormat* fmt,
                              const RectF& rc, D2D1_COLOR_F color) {
    DrawTextW(Utf8ToWide(text), fmt, rc, color);
}

void MainWindow::DrawTextW(const std::wstring& text, IDWriteTextFormat* fmt,
                           const RectF& rc, D2D1_COLOR_F color) {
    if (!fmt || text.empty()) return;
    brush_->SetColor(color);
    rt_->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt,
                   ToD2D(rc.l, rc.t, rc.r, rc.b), brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

float MainWindow::MeasureTextWidth(const std::wstring& text, IDWriteTextFormat* fmt) {
    if (!dwrite_factory_ || !fmt || text.empty()) return 0.0f;
    IDWriteTextLayout* layout = nullptr;
    float width = 0.0f;
    if (SUCCEEDED(dwrite_factory_->CreateTextLayout(
            text.c_str(), static_cast<UINT32>(text.size()), fmt, 1000.0f, 40.0f, &layout)) && layout) {
        DWRITE_TEXT_METRICS m{};
        if (SUCCEEDED(layout->GetMetrics(&m))) {
            width = m.widthIncludingTrailingWhitespace;
        }
        layout->Release();
    }
    return width;
}

void MainWindow::Render() {
    if (!EnsureRenderTarget()) return;

    D2D1_SIZE_F sz = rt_->GetSize();
    ComputeLayout(sz.width, sz.height);
    Palette pal = MakePalette(settings_.dark_theme);
    const int64_t now_ms = NowMs();

    rt_->BeginDraw();
    // Clear to fully transparent so DWM Acrylic glass blur shines through
    rt_->Clear(D2D1::ColorF(0, 0, 0, 0));

    // Base frosted glass tint
    brush_->SetColor(pal.base_tint);
    rt_->FillRectangle(ToD2D(0, 0, sz.width, sz.height), brush_);

    // Soft ambient cyan radial glow in upper-left for layered glass sheen
    {
        ID2D1GradientStopCollection* stops = nullptr;
        D2D1_GRADIENT_STOP gs[2] = {
            {0.0f, pal.glow_cyan},
            {1.0f, D2D1::ColorF(pal.glow_cyan.r, pal.glow_cyan.g, pal.glow_cyan.b, 0.0f)},
        };
        if (SUCCEEDED(rt_->CreateGradientStopCollection(gs, 2, &stops)) && stops) {
            ID2D1RadialGradientBrush* rg = nullptr;
            if (SUCCEEDED(rt_->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(
                        D2D1::Point2F(sz.width * 0.16f, 0.0f),
                        D2D1::Point2F(0, 0),
                        sz.width * 0.60f,
                        sz.height * 0.55f),
                    stops, &rg)) && rg) {
                rt_->FillRectangle(ToD2D(0, 0, sz.width, sz.height), rg);
                rg->Release();
            }
            stops->Release();
        }
    }

    // ─── TOP BAR ───────────────────────────────────────────────────────────────
    brush_->SetColor(pal.topbar_tint);
    rt_->FillRectangle(ToD2D(0, 0, sz.width, kTopBarH), brush_);
    brush_->SetColor(pal.divider);
    rt_->DrawLine(D2D1::Point2F(0, kTopBarH), D2D1::Point2F(sz.width, kTopBarH), brush_, 1.0f);

    DrawRadarIcon(28.0f, kTopBarH * 0.5f, 11.0f, anim_phase_, scanning_);
    DrawTextW(L"Beacon", fmt_title_, {46.0f, 0, 124.0f, kTopBarH}, pal.text_primary);
    DrawTextW(L"Bluetooth Tracker", fmt_subtitle_, {114.0f, 1.0f, 260.0f, kTopBarH}, pal.text_secondary);

    // Top-bar Dark Mode toggle pill
    {
        bool hov = (hovered_.kind == HitKind::kThemeToggle);
        DrawGlassCard(rc_theme_btn_, 14.0f,
                      hov ? pal.control_hover : pal.control_fill,
                      hov ? pal.card_hover_border : pal.control_border,
                      pal.specular);
        DrawThemeIcon(rc_theme_btn_.l + 17.0f, (rc_theme_btn_.t + rc_theme_btn_.b) * 0.5f,
                      6.2f, settings_.dark_theme, pal.accent_bright);
        DrawTextW(settings_.dark_theme ? L"Dark" : L"Light", fmt_ui_bold_,
                  {rc_theme_btn_.l + 30.0f, rc_theme_btn_.t, rc_theme_btn_.r - 6.0f, rc_theme_btn_.b},
                  pal.text_primary);
    }

    // Minimize button
    {
        bool hov = (hovered_.kind == HitKind::kMinimize);
        if (hov) {
            DrawGlassCard(rc_min_btn_, 8.0f, pal.control_hover, pal.control_border, pal.specular);
        }
        float cx = (rc_min_btn_.l + rc_min_btn_.r) * 0.5f;
        float cy = (rc_min_btn_.t + rc_min_btn_.b) * 0.5f;
        brush_->SetColor(pal.text_primary);
        rt_->DrawLine(D2D1::Point2F(cx - 5.5f, cy), D2D1::Point2F(cx + 5.5f, cy), brush_, 1.5f);
    }

    // Close button
    {
        bool hov = (hovered_.kind == HitKind::kClose);
        if (hov) {
            DrawGlassCard(rc_close_btn_, 8.0f, Rgba(244, 63, 94, 0.78f),
                          Rgba(244, 63, 94, 0.95f), Rgba(255, 255, 255, 0.35f));
        }
        float cx = (rc_close_btn_.l + rc_close_btn_.r) * 0.5f;
        float cy = (rc_close_btn_.t + rc_close_btn_.b) * 0.5f;
        brush_->SetColor(hov ? Rgba(255, 255, 255, 1.0f) : pal.text_primary);
        rt_->DrawLine(D2D1::Point2F(cx - 4.8f, cy - 4.8f), D2D1::Point2F(cx + 4.8f, cy + 4.8f), brush_, 1.5f);
        rt_->DrawLine(D2D1::Point2F(cx + 4.8f, cy - 4.8f), D2D1::Point2F(cx - 4.8f, cy + 4.8f), brush_, 1.5f);
    }

    // ─── CONTROL STRIP ─────────────────────────────────────────────────────────
    // Scan / Stop glowing pill button
    {
        bool hov = (hovered_.kind == HitKind::kScanToggle);
        D2D1_COLOR_F fill = scanning_
            ? (hov ? Rgba(6, 182, 212, 0.34f) : pal.accent_fill)
            : (hov ? Rgba(6, 182, 212, 0.88f) : pal.accent);
        D2D1_COLOR_F border = scanning_ ? pal.accent_bright : Rgba(255, 255, 255, 0.30f);
        DrawGlassCard(rc_scan_btn_, 17.0f, fill, border, pal.specular);

        float dot_cx = rc_scan_btn_.l + 20.0f;
        float dot_cy = (rc_scan_btn_.t + rc_scan_btn_.b) * 0.5f;
        if (scanning_) {
            DrawRadarIcon(dot_cx, dot_cy, 7.5f, anim_phase_, true);
            DrawTextW(L"Stop Scan", fmt_ui_bold_,
                      {rc_scan_btn_.l + 34.0f, rc_scan_btn_.t, rc_scan_btn_.r - 8.0f, rc_scan_btn_.b},
                      pal.text_primary);
        } else {
            brush_->SetColor(Rgba(255, 255, 255, 1.0f));
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dot_cx, dot_cy), 4.0f, 4.0f), brush_);
            DrawTextW(L"Start Scan", fmt_ui_bold_,
                      {rc_scan_btn_.l + 34.0f, rc_scan_btn_.t, rc_scan_btn_.r - 8.0f, rc_scan_btn_.b},
                      Rgba(255, 255, 255, 1.0f));
        }
    }

    // Search glass text box
    {
        bool hov = (hovered_.kind == HitKind::kSearchBox || hovered_.kind == HitKind::kSearchClear);
        DrawGlassCard(rc_search_box_, 10.0f,
                      search_focused_ ? pal.control_hover : pal.control_fill,
                      search_focused_ ? pal.accent_bright : (hov ? pal.card_hover_border : pal.control_border),
                      pal.specular);

        // Magnifying glass vector icon
        float mx = rc_search_box_.l + 16.0f;
        float my = (rc_search_box_.t + rc_search_box_.b) * 0.5f - 1.0f;
        brush_->SetColor(pal.text_muted);
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(mx, my), 4.8f, 4.8f), brush_, 1.4f);
        rt_->DrawLine(D2D1::Point2F(mx + 3.4f, my + 3.4f), D2D1::Point2F(mx + 6.8f, my + 6.8f), brush_, 1.5f);

        RectF text_rc = {rc_search_box_.l + 30.0f, rc_search_box_.t,
                         rc_search_box_.r - (search_text_.empty() ? 10.0f : 30.0f), rc_search_box_.b};
        if (search_text_.empty()) {
            DrawTextW(L"Search name, MAC address, or vendor...", fmt_ui_, text_rc, pal.text_muted);
        } else {
            std::wstring wq = Utf8ToWide(search_text_);
            if (search_select_all_ && search_focused_) {
                float tw = std::min(text_rc.Width(), MeasureTextWidth(wq, fmt_ui_));
                brush_->SetColor(D2D1::ColorF(pal.accent.r, pal.accent.g, pal.accent.b, 0.30f));
                rt_->FillRoundedRectangle(
                    D2D1::RoundedRect(ToD2D(text_rc.l - 2.0f, text_rc.t + 6.0f, text_rc.l + tw + 2.0f, text_rc.b - 6.0f), 4.0f, 4.0f),
                    brush_);
            }
            DrawTextW(wq, fmt_ui_, text_rc, pal.text_primary);
        }

        // Caret when focused
        if (search_focused_ && (static_cast<int>(anim_phase_ * 2.0f) % 2 == 0)) {
            float tw = search_text_.empty() ? 0.0f : MeasureTextWidth(Utf8ToWide(search_text_), fmt_ui_);
            float cx = std::min(text_rc.r - 1.0f, text_rc.l + tw + 1.0f);
            brush_->SetColor(pal.accent_bright);
            rt_->DrawLine(D2D1::Point2F(cx, text_rc.t + 8.0f), D2D1::Point2F(cx, text_rc.b - 8.0f), brush_, 1.5f);
        }

        // Clear 'x' button
        if (!search_text_.empty()) {
            bool chov = (hovered_.kind == HitKind::kSearchClear);
            float cx = (rc_search_clear_.l + rc_search_clear_.r) * 0.5f;
            float cy = (rc_search_clear_.t + rc_search_clear_.b) * 0.5f;
            if (chov) {
                brush_->SetColor(pal.control_hover);
                rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 9.0f, 9.0f), brush_);
            }
            brush_->SetColor(chov ? pal.text_primary : pal.text_secondary);
            rt_->DrawLine(D2D1::Point2F(cx - 3.5f, cy - 3.5f), D2D1::Point2F(cx + 3.5f, cy + 3.5f), brush_, 1.4f);
            rt_->DrawLine(D2D1::Point2F(cx + 3.5f, cy - 3.5f), D2D1::Point2F(cx - 3.5f, cy + 3.5f), brush_, 1.4f);
        }
    }

    // Hide Unnamed toggle chip
    {
        bool hov = (hovered_.kind == HitKind::kHideUnnamed);
        bool on = settings_.hide_unnamed;
        DrawGlassCard(rc_hide_unnamed_, 14.0f,
                      on ? pal.accent_fill : (hov ? pal.control_hover : pal.control_fill),
                      on ? pal.accent_bright : (hov ? pal.card_hover_border : pal.control_border),
                      pal.specular);
        float dcx = rc_hide_unnamed_.l + 15.0f;
        float dcy = (rc_hide_unnamed_.t + rc_hide_unnamed_.b) * 0.5f;
        brush_->SetColor(on ? pal.accent_bright : pal.text_muted);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 3.8f, 3.8f), brush_);
        DrawTextW(L"Hide Unnamed", fmt_ui_,
                  {rc_hide_unnamed_.l + 26.0f, rc_hide_unnamed_.t, rc_hide_unnamed_.r - 8.0f, rc_hide_unnamed_.b},
                  on ? pal.text_primary : pal.text_secondary);
    }

    // Sort cycle pill
    {
        bool hov = (hovered_.kind == HitKind::kSortCycle);
        DrawGlassCard(rc_sort_btn_, 14.0f,
                      hov ? pal.control_hover : pal.control_fill,
                      hov ? pal.card_hover_border : pal.control_border,
                      pal.specular);
        const wchar_t* sort_label = L"Sort: Signal";
        if (settings_.sort_mode == SortMode::kRecent) sort_label = L"Sort: Recent";
        else if (settings_.sort_mode == SortMode::kName) sort_label = L"Sort: Name";
        DrawTextW(sort_label, fmt_center_, rc_sort_btn_, pal.text_primary);
    }

    // Clear button
    {
        bool hov = (hovered_.kind == HitKind::kClearDevices);
        DrawGlassCard(rc_clear_btn_, 14.0f,
                      hov ? pal.control_hover : pal.control_fill,
                      hov ? pal.card_hover_border : pal.control_border,
                      pal.specular);
        DrawTextW(L"Clear", fmt_center_, rc_clear_btn_, pal.text_secondary);
    }

    // ─── SCROLLABLE GLASS DEVICE LIST ──────────────────────────────────────────
    rt_->PushAxisAlignedClip(
        ToD2D(rc_list_area_.l - 2.0f, rc_list_area_.t, rc_list_area_.r + 2.0f, rc_list_area_.b),
        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (visible_devices_.empty()) {
        RectF empty_rc = {rc_list_area_.l, rc_list_area_.t + 24.0f, rc_list_area_.r, rc_list_area_.t + 164.0f};
        DrawGlassCard(empty_rc, 16.0f, pal.card_fill, pal.card_border, pal.specular);

        float cx = (empty_rc.l + empty_rc.r) * 0.5f;
        DrawRadarIcon(cx, empty_rc.t + 40.0f, 16.0f, anim_phase_, scanning_);

        std::string ble_st = ble_scanner_.StatusMessage();
        std::string title;
        std::string sub;
        if (!search_text_.empty() || (settings_.hide_unnamed && stats_.total > 0)) {
            title = "No matching devices";
            sub = "Try clearing your search filter or turning off Hide Unnamed.";
        } else if (!classic_scanner_.HasRadio() && !ble_st.empty() && ble_st != "BLE active") {
            title = ble_st;
            sub = "Turn on Bluetooth in Windows Settings, then press Start Scan.";
        } else if (scanning_) {
            title = "Listening for nearby Bluetooth devices...";
            sub = "BLE advertisements and Classic Bluetooth devices will appear here automatically.";
        } else {
            title = "Scanner paused";
            sub = "Click Start Scan to discover nearby Bluetooth devices and their MAC addresses.";
        }

        DrawTextUtf8(title, fmt_center_bold_, {empty_rc.l + 20.0f, empty_rc.t + 68.0f, empty_rc.r - 20.0f, empty_rc.t + 94.0f}, pal.text_primary);
        DrawTextUtf8(sub, fmt_center_small_, {empty_rc.l + 20.0f, empty_rc.t + 96.0f, empty_rc.r - 20.0f, empty_rc.t + 124.0f}, pal.text_secondary);
    } else {
        float card_r = rc_list_area_.r - (content_height_ > rc_list_area_.Height() ? 4.0f : 0.0f);
        float stride = kCardH + kCardGap;

        for (int i = 0; i < static_cast<int>(visible_devices_.size()); ++i) {
            float top = rc_list_area_.t + i * stride - scroll_y_;
            float bot = top + kCardH;
            if (bot < rc_list_area_.t - 4.0f || top > rc_list_area_.b + 4.0f) {
                continue;
            }

            const BluetoothDevice& dev = visible_devices_[static_cast<size_t>(i)];
            RectF card_rc = {rc_list_area_.l, top, card_r, bot};
            bool card_hov = (hovered_.item_index == i) ||
                            (card_rc.Contains(mouse_x_, mouse_y_) && rc_list_area_.Contains(mouse_x_, mouse_y_));

            DrawGlassCard(card_rc, 12.0f,
                          card_hov ? pal.card_hover : pal.card_fill,
                          card_hov ? pal.card_hover_border : pal.card_border,
                          pal.specular);

            // Left: 4-bar signal meter + dBm readout
            int bars = RssiToSignalBars(dev.rssi, dev.has_rssi);
            DrawSignalBars(card_rc.l + 16.0f, top + 14.0f, bars, dev.has_rssi, pal.text_muted);

            std::string sig_label;
            if (dev.has_rssi) {
                sig_label = std::to_string(dev.rssi) + " dBm";
            } else if (dev.paired) {
                sig_label = "Paired";
            } else {
                sig_label = "Classic";
            }
            DrawTextUtf8(sig_label, fmt_center_small_,
                         {card_rc.l + 6.0f, top + 38.0f, card_rc.l + 64.0f, top + 56.0f},
                         pal.text_secondary);

            // Subtle vertical divider
            brush_->SetColor(pal.divider);
            rt_->DrawLine(D2D1::Point2F(card_rc.l + 68.0f, top + 13.0f),
                          D2D1::Point2F(card_rc.l + 68.0f, bot - 13.0f), brush_, 1.0f);

            // Right: Copy MAC button
            RectF copy_rc = {card_r - 12.0f - 86.0f, top + 17.0f, card_r - 12.0f, top + 49.0f};
            bool is_copied = (copied_address_ == dev.address && now_ms < copied_until_ms_);
            bool copy_hov = (hovered_.kind == HitKind::kCopyMac && hovered_.item_index == i);

            if (is_copied) {
                DrawGlassCard(copy_rc, 9.0f,
                              D2D1::ColorF(pal.emerald.r, pal.emerald.g, pal.emerald.b, 0.24f),
                              pal.emerald, pal.specular);
                DrawTextW(L"Copied!", fmt_center_bold_, copy_rc, pal.emerald);
            } else {
                DrawGlassCard(copy_rc, 9.0f,
                              copy_hov ? pal.accent_fill : pal.control_fill,
                              copy_hov ? pal.accent_bright : pal.control_border,
                              pal.specular);
                DrawTextW(L"Copy MAC", fmt_center_bold_, copy_rc,
                          copy_hov ? pal.accent_bright : pal.text_primary);
            }

            // Center top row: Device Name + Pills (Vendor, Type, Paired)
            float cx = card_rc.l + 78.0f;
            float max_x = copy_rc.l - 12.0f;

            // Reserve space for pills on the right of the name if needed
            auto draw_pill = [&](const std::wstring& label, D2D1_COLOR_F fg, D2D1_COLOR_F bg, float& cursor_x) {
                float pw = MeasureTextWidth(label, fmt_small_bold_) + 14.0f;
                if (cursor_x + pw > max_x) return;
                RectF prc = {cursor_x, top + 13.0f, cursor_x + pw, top + 31.0f};
                brush_->SetColor(bg);
                rt_->FillRoundedRectangle(D2D1::RoundedRect(ToD2D(prc.l, prc.t, prc.r, prc.b), 9.0f, 9.0f), brush_);
                brush_->SetColor(D2D1::ColorF(fg.r, fg.g, fg.b, 0.45f));
                rt_->DrawRoundedRectangle(D2D1::RoundedRect(ToD2D(prc.l, prc.t, prc.r, prc.b), 9.0f, 9.0f), brush_, 0.9f);
                DrawTextW(label, fmt_small_bold_, prc, fg);
                cursor_x += pw + 6.0f;
            };

            std::wstring wname = dev.name.empty() ? L"Unnamed Device" : Utf8ToWide(dev.name);
            IDWriteTextFormat* name_fmt = dev.name.empty() ? fmt_device_unnamed_ : fmt_device_name_;
            float name_w = std::min(max_x - cx - 72.0f, MeasureTextWidth(wname, name_fmt) + 4.0f);
            name_w = std::max(80.0f, name_w);
            DrawTextW(wname, name_fmt, {cx, top + 10.0f, cx + name_w, top + 33.0f},
                      dev.name.empty() ? pal.text_muted : pal.text_primary);

            float pill_x = cx + name_w + 8.0f;

            // Type pill (BLE / Classic / Dual)
            if (dev.type == DeviceType::kBle) {
                draw_pill(L"BLE", pal.accent_bright,
                          D2D1::ColorF(pal.accent.r, pal.accent.g, pal.accent.b, 0.16f), pill_x);
            } else if (dev.type == DeviceType::kClassic) {
                draw_pill(L"Classic", pal.classic_blue,
                          D2D1::ColorF(pal.classic_blue.r, pal.classic_blue.g, pal.classic_blue.b, 0.16f), pill_x);
            } else {
                draw_pill(L"Dual", pal.dual_teal,
                          D2D1::ColorF(pal.dual_teal.r, pal.dual_teal.g, pal.dual_teal.b, 0.16f), pill_x);
            }

            // Vendor pill (if decoded)
            if (!dev.vendor.empty()) {
                draw_pill(Utf8ToWide(dev.vendor), pal.text_secondary, pal.control_fill, pill_x);
            }

            // Paired badge
            if (dev.paired) {
                draw_pill(L"Paired", pal.emerald,
                          D2D1::ColorF(pal.emerald.r, pal.emerald.g, pal.emerald.b, 0.16f), pill_x);
            }

            // Center bottom row: Monospace MAC address + Last Seen
            bool mac_hov = (hovered_.kind == HitKind::kMacText && hovered_.item_index == i);
            DrawTextUtf8(dev.mac_str, fmt_mono_, {cx, top + 35.0f, cx + 150.0f, bot - 8.0f},
                         mac_hov ? pal.accent_bright : pal.text_primary);

            std::string seen_txt = "·  " + FormatLastSeen(now_ms - dev.last_seen_ms);
            DrawTextUtf8(seen_txt, fmt_small_, {cx + 148.0f, top + 36.0f, max_x, bot - 8.0f}, pal.text_muted);
        }
    }

    rt_->PopAxisAlignedClip();

    // Thin translucent scrollbar
    if (rc_scrollbar_thumb_.Height() > 0.0f) {
        brush_->SetColor(pal.scrollbar_track);
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(ToD2D(rc_scrollbar_track_.l, rc_scrollbar_track_.t,
                                    rc_scrollbar_track_.r, rc_scrollbar_track_.b), 3.0f, 3.0f), brush_);
        bool sb_hov = dragging_scrollbar_ || hovered_.kind == HitKind::kScrollbarThumb;
        brush_->SetColor(sb_hov ? pal.accent_bright : pal.scrollbar_thumb);
        rt_->FillRoundedRectangle(
            D2D1::RoundedRect(ToD2D(rc_scrollbar_thumb_.l, rc_scrollbar_thumb_.t,
                                    rc_scrollbar_thumb_.r, rc_scrollbar_thumb_.b), 3.0f, 3.0f), brush_);
    }

    // ─── FOOTER ────────────────────────────────────────────────────────────────
    brush_->SetColor(pal.divider);
    rt_->DrawLine(D2D1::Point2F(0, rc_footer_.t), D2D1::Point2F(sz.width, rc_footer_.t), brush_, 1.0f);

    // Left: live status dot + count
    {
        float fy = rc_footer_.t + kFooterH * 0.5f;
        brush_->SetColor(scanning_ ? pal.emerald : pal.text_muted);
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kPadX + 4.0f, fy), 3.8f, 3.8f), brush_);

        std::string status_line = scanning_ ? "Scanning · " : "Paused · ";
        status_line += std::to_string(stats_.total) + (stats_.total == 1 ? " device" : " devices");
        if (stats_.total > 0) {
            status_line += " (" + std::to_string(stats_.ble_count) + " BLE";
            if (stats_.classic_count > 0) {
                status_line += ", " + std::to_string(stats_.classic_count) + " Classic";
            }
            if (stats_.dual_count > 0) {
                status_line += ", " + std::to_string(stats_.dual_count) + " Dual";
            }
            status_line += ")";
        }
        DrawTextUtf8(status_line, fmt_small_,
                     {kPadX + 14.0f, rc_footer_.t, sz.width * 0.45f, rc_footer_.b}, pal.text_secondary);
    }

    // Center: Made by pixelat3 ❤️
    {
        std::wstring credit = L"Made by pixelat3";
        float cw = MeasureTextWidth(credit, fmt_small_);
        float start_x = (sz.width - (cw + 16.0f)) * 0.5f;
        DrawTextW(credit, fmt_small_, {start_x, rc_footer_.t, start_x + cw + 4.0f, rc_footer_.b}, pal.text_secondary);
        DrawHeart(start_x + cw + 10.0f, rc_footer_.t + kFooterH * 0.5f + 0.5f, 9.5f, pal.coral);
    }

    // Right: clickable Beacon v0.1.0 pill
    {
        bool hov = (hovered_.kind == HitKind::kVersionLink);
        DrawGlassCard(rc_version_btn_, 12.0f,
                      hov ? pal.accent_fill : pal.control_fill,
                      hov ? pal.accent_bright : pal.control_border,
                      pal.specular);
        DrawTextW(kAppVersionLabelW, fmt_center_small_, rc_version_btn_,
                  hov ? pal.accent_bright : pal.text_secondary);
    }

    HRESULT hr = rt_->EndDraw();
    if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
        DiscardRenderTarget();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

LRESULT CALLBACK MainWindow::WndProcStatic(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return self->WndProc(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::WndProc(UINT msg, WPARAM wParam, LPARAM lParam) {
    const float scale = static_cast<float>(dpi_) / 96.0f;
    auto to_dip = [scale](int px) { return static_cast<float>(px) / scale; };

    switch (msg) {
        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                return 0; // Frameless client area with full DWM glass backdrop
            }
            return DefWindowProcW(hwnd_, msg, wParam, lParam);

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = MulDiv(620, static_cast<int>(dpi_), 96);
            mmi->ptMinTrackSize.y = MulDiv(460, static_cast<int>(dpi_), 96);
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            RECT wr{};
            GetWindowRect(hwnd_, &wr);
            const int border = MulDiv(6, static_cast<int>(dpi_), 96);

            bool left   = pt.x < wr.left + border;
            bool right  = pt.x >= wr.right - border;
            bool top    = pt.y < wr.top + border;
            bool bottom = pt.y >= wr.bottom - border;

            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;

            ScreenToClient(hwnd_, &pt);
            float dx = to_dip(pt.x);
            float dy = to_dip(pt.y);
            if (dy < kTopBarH) {
                HitResult hr = HitTest(dx, dy);
                if (hr.kind == HitKind::kNone) {
                    return HTCAPTION; // Draggable glass top bar
                }
            }
            return HTCLIENT;
        }

        case WM_DPICHANGED: {
            UINT new_dpi = HIWORD(wParam);
            UpdateDpi(new_dpi);
            auto* suggested = reinterpret_cast<RECT*>(lParam);
            if (suggested) {
                SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_SIZE: {
            UINT w = LOWORD(lParam);
            UINT h = HIWORD(lParam);
            if (rt_ && w > 0 && h > 0) {
                rt_->Resize(D2D1::SizeU(w, h));
            }
            ClampScroll();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd_, &ps);
            Render();
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_TIMER: {
            if (wParam == kTimerAnimId) {
                anim_phase_ += 0.032f;
                if (anim_phase_ > 1000.0f) anim_phase_ = std::fmod(anim_phase_, 1.0f);
                if (store_.Revision() != last_store_revision_) {
                    RefreshDeviceSnapshot();
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!mouse_tracking_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                mouse_tracking_ = true;
            }
            mouse_x_ = to_dip(GET_X_LPARAM(lParam));
            mouse_y_ = to_dip(GET_Y_LPARAM(lParam));

            if (dragging_scrollbar_) {
                float view_h = rc_list_area_.Height();
                float track_h = rc_scrollbar_track_.Height();
                float thumb_h = rc_scrollbar_thumb_.Height();
                float usable = std::max(1.0f, track_h - thumb_h);
                float dy = mouse_y_ - drag_start_mouse_y_;
                float max_scroll = std::max(0.0f, content_height_ - view_h);
                scroll_y_ = std::clamp(drag_start_scroll_y_ + (dy / usable) * max_scroll, 0.0f, max_scroll);
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }

            hovered_ = HitTest(mouse_x_, mouse_y_);
            if (hovered_.kind == HitKind::kSearchBox) {
                SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
            } else if (hovered_.kind != HitKind::kNone) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
            } else {
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_MOUSELEAVE: {
            mouse_tracking_ = false;
            mouse_x_ = -1.0f;
            mouse_y_ = -1.0f;
            hovered_ = {};
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            scroll_y_ -= (static_cast<float>(delta) / 120.0f) * 48.0f;
            ClampScroll();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            float x = to_dip(GET_X_LPARAM(lParam));
            float y = to_dip(GET_Y_LPARAM(lParam));
            HitResult hr = HitTest(x, y);

            search_focused_ = (hr.kind == HitKind::kSearchBox);
            search_select_all_ = false;

            switch (hr.kind) {
                case HitKind::kClose:
                    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
                    break;
                case HitKind::kMinimize:
                    ShowWindow(hwnd_, SW_MINIMIZE);
                    break;
                case HitKind::kThemeToggle:
                    settings_.dark_theme = !settings_.dark_theme;
                    SaveSettingsToDisk(settings_);
                    ApplyGlassBackdrop();
                    break;
                case HitKind::kScanToggle:
                    if (scanning_) StopScanning();
                    else StartScanning();
                    break;
                case HitKind::kSearchClear:
                    search_text_.clear();
                    search_focused_ = true;
                    RefreshDeviceSnapshot();
                    break;
                case HitKind::kHideUnnamed:
                    settings_.hide_unnamed = !settings_.hide_unnamed;
                    SaveSettingsToDisk(settings_);
                    RefreshDeviceSnapshot();
                    break;
                case HitKind::kSortCycle:
                    if (settings_.sort_mode == SortMode::kSignal) settings_.sort_mode = SortMode::kRecent;
                    else if (settings_.sort_mode == SortMode::kRecent) settings_.sort_mode = SortMode::kName;
                    else settings_.sort_mode = SortMode::kSignal;
                    SaveSettingsToDisk(settings_);
                    RefreshDeviceSnapshot();
                    break;
                case HitKind::kClearDevices:
                    store_.Clear();
                    scroll_y_ = 0.0f;
                    RefreshDeviceSnapshot();
                    break;
                case HitKind::kCopyMac:
                case HitKind::kMacText:
                    if (hr.item_index >= 0 && hr.item_index < static_cast<int>(visible_devices_.size())) {
                        const auto& d = visible_devices_[static_cast<size_t>(hr.item_index)];
                        CopyMacToClipboard(d.address, d.mac_str);
                    }
                    break;
                case HitKind::kScrollbarThumb:
                    dragging_scrollbar_ = true;
                    drag_start_mouse_y_ = y;
                    drag_start_scroll_y_ = scroll_y_;
                    SetCapture(hwnd_);
                    break;
                case HitKind::kScrollbarTrack: {
                    float view_h = rc_list_area_.Height();
                    float max_scroll = std::max(0.0f, content_height_ - view_h);
                    float frac = std::clamp((y - rc_scrollbar_track_.t) / std::max(1.0f, rc_scrollbar_track_.Height()), 0.0f, 1.0f);
                    scroll_y_ = frac * max_scroll;
                    ClampScroll();
                    break;
                }
                case HitKind::kVersionLink:
                    ShellExecuteW(hwnd_, L"open", kReleaseUrlW, nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                default:
                    break;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (dragging_scrollbar_) {
                dragging_scrollbar_ = false;
                ReleaseCapture();
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (search_focused_) {
                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                if (ctrl && wParam == 'A') {
                    search_select_all_ = true;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (ctrl && wParam == 'V') {
                    if (OpenClipboard(hwnd_)) {
                        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                        if (hData) {
                            const wchar_t* ws = static_cast<const wchar_t*>(GlobalLock(hData));
                            if (ws) {
                                int needed = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
                                if (needed > 1) {
                                    std::string pasted(static_cast<size_t>(needed - 1), '\0');
                                    WideCharToMultiByte(CP_UTF8, 0, ws, -1, pasted.data(), needed - 1, nullptr, nullptr);
                                    if (search_select_all_) {
                                        search_text_.clear();
                                        search_select_all_ = false;
                                    }
                                    for (char ch : pasted) {
                                        if (static_cast<unsigned char>(ch) >= 32 && search_text_.size() < 64) {
                                            search_text_.push_back(ch);
                                        }
                                    }
                                    RefreshDeviceSnapshot();
                                }
                                GlobalUnlock(hData);
                            }
                        }
                        CloseClipboard();
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wParam == VK_ESCAPE) {
                    search_focused_ = false;
                    search_select_all_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            return 0;
        }

        case WM_CHAR: {
            if (!search_focused_) return 0;
            wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch == L'\b') {
                if (search_select_all_) {
                    search_text_.clear();
                    search_select_all_ = false;
                } else if (!search_text_.empty()) {
                    search_text_.pop_back();
                }
                RefreshDeviceSnapshot();
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (ch >= 32 && ch < 127) {
                if (search_select_all_) {
                    search_text_.clear();
                    search_select_all_ = false;
                }
                if (search_text_.size() < 64) {
                    search_text_.push_back(static_cast<char>(ch));
                    RefreshDeviceSnapshot();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd_, kTimerAnimId);
            StopScanning();
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

} // namespace beacon
#endif
