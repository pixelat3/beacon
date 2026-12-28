#pragma once

#ifdef _WIN32
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <cstdint>
#include <string>
#include <vector>

#include "ble_scanner.h"
#include "classic_bt_scanner.h"
#include "device_store.h"
#include "settings.h"

namespace beacon {

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    bool Create(HINSTANCE hinst, int nCmdShow);
    int RunMessageLoop();

private:
    enum class HitKind {
        kNone,
        kThemeToggle,
        kMinimize,
        kClose,
        kScanToggle,
        kSearchBox,
        kSearchClear,
        kHideUnnamed,
        kSortCycle,
        kClearDevices,
        kCopyMac,
        kMacText,
        kScrollbarTrack,
        kScrollbarThumb,
        kVersionLink,
    };

    struct HitResult {
        HitKind kind = HitKind::kNone;
        int item_index = -1;
    };

    struct RectF {
        float l = 0, t = 0, r = 0, b = 0;
        bool Contains(float x, float y) const { return x >= l && x <= r && y >= t && y <= b; }
        float Width() const { return r - l; }
        float Height() const { return b - t; }
    };

    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam);

    bool InitDeviceIndependentResources();
    bool EnsureRenderTarget();
    void DiscardRenderTarget();
    void ApplyGlassBackdrop();
    void UpdateDpi(UINT new_dpi);

    void StartScanning();
    void StopScanning();
    void RefreshDeviceSnapshot();
    void CopyMacToClipboard(uint64_t address, const std::string& mac);
    void ClampScroll();

    void ComputeLayout(float w, float h);
    HitResult HitTest(float x, float y) const;
    void Render();

    // Drawing helpers
    void DrawGlassCard(const RectF& rc, float radius, D2D1_COLOR_F fill, D2D1_COLOR_F border, D2D1_COLOR_F specular);
    void DrawRadarIcon(float cx, float cy, float radius, float pulse_phase, bool active);
    void DrawThemeIcon(float cx, float cy, float r, bool is_dark, D2D1_COLOR_F color);
    void DrawSignalBars(float x, float y, int bars, bool has_rssi, D2D1_COLOR_F muted_col);
    void DrawHeart(float cx, float cy, float size, D2D1_COLOR_F color);
    void DrawTextUtf8(const std::string& text, IDWriteTextFormat* fmt, const RectF& rc, D2D1_COLOR_F color);
    void DrawTextW(const std::wstring& text, IDWriteTextFormat* fmt, const RectF& rc, D2D1_COLOR_F color);
    float MeasureTextWidth(const std::wstring& text, IDWriteTextFormat* fmt);

    HWND hwnd_ = nullptr;
    HINSTANCE hinst_ = nullptr;
    UINT dpi_ = 96;
    float client_w_ = 700.0f;
    float client_h_ = 580.0f;

    // Direct2D / DirectWrite
    ID2D1Factory* d2d_factory_ = nullptr;
    IDWriteFactory* dwrite_factory_ = nullptr;
    ID2D1HwndRenderTarget* rt_ = nullptr;
    ID2D1SolidColorBrush* brush_ = nullptr;

    IDWriteTextFormat* fmt_title_ = nullptr;
    IDWriteTextFormat* fmt_subtitle_ = nullptr;
    IDWriteTextFormat* fmt_ui_ = nullptr;
    IDWriteTextFormat* fmt_ui_bold_ = nullptr;
    IDWriteTextFormat* fmt_device_name_ = nullptr;
    IDWriteTextFormat* fmt_device_unnamed_ = nullptr;
    IDWriteTextFormat* fmt_mono_ = nullptr;
    IDWriteTextFormat* fmt_small_ = nullptr;
    IDWriteTextFormat* fmt_small_bold_ = nullptr;
    IDWriteTextFormat* fmt_center_ = nullptr;
    IDWriteTextFormat* fmt_center_bold_ = nullptr;
    IDWriteTextFormat* fmt_center_small_ = nullptr;

    // App state
    AppSettings settings_;
    DeviceStore store_;
    BleScanner ble_scanner_;
    ClassicBtScanner classic_scanner_;
    bool scanning_ = false;
    uint64_t last_store_revision_ = 0;
    std::vector<BluetoothDevice> visible_devices_;
    DeviceStats stats_{};

    // Search input
    std::string search_text_;
    bool search_focused_ = false;
    bool search_select_all_ = false;

    // Scroll state
    float scroll_y_ = 0.0f;
    float content_height_ = 0.0f;
    bool dragging_scrollbar_ = false;
    float drag_start_mouse_y_ = 0.0f;
    float drag_start_scroll_y_ = 0.0f;

    // Interaction & animation state
    HitResult hovered_{};
    float mouse_x_ = -1.0f;
    float mouse_y_ = -1.0f;
    bool mouse_tracking_ = false;
    float anim_phase_ = 0.0f;
    uint64_t copied_address_ = 0;
    int64_t copied_until_ms_ = 0;

    // Layout rects (in DIPs)
    RectF rc_topbar_{};
    RectF rc_theme_btn_{};
    RectF rc_min_btn_{};
    RectF rc_close_btn_{};

    RectF rc_scan_btn_{};
    RectF rc_search_box_{};
    RectF rc_search_clear_{};
    RectF rc_hide_unnamed_{};
    RectF rc_sort_btn_{};
    RectF rc_clear_btn_{};

    RectF rc_list_area_{};
    RectF rc_scrollbar_track_{};
    RectF rc_scrollbar_thumb_{};

    RectF rc_footer_{};
    RectF rc_version_btn_{};
};

} // namespace beacon
#endif
