// QTTabBar Native Owner-Drawn ButtonBar Control (replaces WinForms QTButtonBar)

#pragma once

#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "qt/qt_enums.h"
#include "qt/qt_config.h"
#include "theme.h"

namespace qt::ui {

struct ToolbarButtonVisual {
    int32_t      button_id = BII_SEPARATOR;
    RECT         rect{};
    std::wstring label;
    VectorIcon   icon = VectorIcon::Options;
    bool         has_dropdown = false;
    bool         toggled      = false;
};

class ButtonBarControl {
public:
    ButtonBarControl();
    ~ButtonBarControl();

    bool Create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h);
    void Destroy();
    HWND Hwnd() const { return hwnd_; }

    void SetDarkMode(bool dark);
    void SetTopMostState(bool topmost);
    void SetLockedState(bool locked);
    void SetClockText(const std::wstring& text);
    void FocusFilterBox();
    void Refresh();

    int DesiredHeight() const;

    // Callbacks
    std::function<void(int32_t button_id, POINT popup_pt)> on_button_click;
    std::function<void(const std::wstring& filter_text)>   on_filter_changed;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void RebuildButtons(int width);
    void Paint(HDC hdc, const RECT& rc);
    int  HitTest(POINT pt) const;

    HWND                             hwnd_        = nullptr;
    HWND                             filter_edit_ = nullptr;
    HINSTANCE                        hinst_       = nullptr;
    UiPalette                        palette_     = MakePalette(false);
    UINT                             dpi_         = 96;
    HFONT                            font_        = nullptr;
    HBRUSH                           edit_brush_  = nullptr;

    std::vector<ToolbarButtonVisual> buttons_;
    int                              hover_idx_   = -1;
    int                              press_idx_   = -1;
    bool                             tracking_    = false;
    bool                             topmost_     = false;
    bool                             locked_      = false;
    std::wstring                     clock_text_;
};

} // namespace qt::ui
