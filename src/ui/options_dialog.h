// QTTabBar Native 14-Category Win32 Options Dialog (replaces WPF OptionsDialog)

#pragma once

#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "qt/qt_config.h"
#include "theme.h"

namespace qt::ui {

class OptionsDialogWnd {
public:
    OptionsDialogWnd();
    ~OptionsDialogWnd();

    bool Show(HINSTANCE hinst, HWND owner, bool dark,
              std::function<void()> on_applied = nullptr);
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void BuildCategoryControls(int cat_index);
    void ClearCategoryControls();
    void ApplyChanges();
    void PaintChrome(HDC hdc, const RECT& rc);

    struct BoundBool {
        HWND hwnd = nullptr;
        bool* ptr = nullptr;
    };
    struct BoundInt {
        HWND hwnd = nullptr;
        int32_t* ptr = nullptr;
    };

    HWND                  hwnd_        = nullptr;
    HINSTANCE             hinst_       = nullptr;
    UiPalette             palette_     = MakePalette(false);
    UINT                  dpi_         = 96;
    HFONT                 font_        = nullptr;
    HFONT                 font_bold_   = nullptr;
    HFONT                 font_title_  = nullptr;
    HBRUSH                bg_brush_    = nullptr;
    HBRUSH                card_brush_  = nullptr;

    Config                working_;
    int                   selected_cat_ = 0;
    int                   hover_cat_    = -1;
    std::vector<HWND>     page_controls_;
    std::vector<BoundBool>bound_bools_;
    std::vector<BoundInt> bound_ints_;
    HWND                  btn_ok_     = nullptr;
    HWND                  btn_cancel_ = nullptr;
    HWND                  btn_apply_  = nullptr;
    std::function<void()> on_applied_;
};

} // namespace qt::ui
