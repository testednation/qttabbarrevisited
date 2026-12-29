// QTTabBar Native Floating Popups: PreviewTooltip, SubDirTip & Ctrl+Tab Switcher

#pragma once

#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "qt/qt_tab_model.h"
#include "theme.h"

namespace qt::ui {

// ============================================================================
// Hover File Preview Tooltip (Image + Text + File Metadata Footer)
// ============================================================================
class PreviewTooltipWnd {
public:
    PreviewTooltipWnd();
    ~PreviewTooltipWnd();

    bool ShowForFile(HINSTANCE hinst, const std::wstring& file_path, POINT anchor, bool dark);
    void Hide();
    bool IsVisible() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_); }
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void Paint(HDC hdc, const RECT& rc);

    HWND             hwnd_      = nullptr;
    UiPalette        palette_   = MakePalette(false);
    HFONT            font_mono_ = nullptr;
    HFONT            font_ui_   = nullptr;
    Gdiplus::Bitmap* image_     = nullptr;
    std::wstring     title_;
    std::wstring     text_body_;
    std::wstring     meta_footer_;
};

// ============================================================================
// SubDirTip Hover Folder Flyout Menu
// ============================================================================
class SubDirTipWnd {
public:
    SubDirTipWnd();
    ~SubDirTipWnd();

    bool ShowForFolder(HINSTANCE hinst, const std::wstring& dir_path, POINT anchor, bool dark,
                       std::function<void(const std::wstring& path, bool new_tab)> on_pick);
    void Hide();
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void Paint(HDC hdc, const RECT& rc);

    struct Row {
        std::wstring name;
        std::wstring full_path;
        bool         is_dir = false;
    };

    HWND             hwnd_    = nullptr;
    UiPalette        palette_ = MakePalette(false);
    HFONT            font_    = nullptr;
    std::wstring     folder_title_;
    std::vector<Row> rows_;
    int              hover_row_ = -1;
    std::function<void(const std::wstring&, bool)> on_pick_;
};

// ============================================================================
// Ctrl+Tab Visual Tab Switcher Overlay
// ============================================================================
class TabSwitcherWnd {
public:
    TabSwitcherWnd();
    ~TabSwitcherWnd();

    bool Show(HINSTANCE hinst, HWND owner, const TabBarModel& model, bool dark,
              std::function<void(size_t idx)> on_commit);
    void Cycle(int delta);
    void Commit();
    void Cancel();
    bool IsVisible() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_); }
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void Paint(HDC hdc, const RECT& rc);

    HWND                           hwnd_    = nullptr;
    UiPalette                      palette_ = MakePalette(false);
    HFONT                          font_    = nullptr;
    HFONT                          font_b_  = nullptr;
    std::vector<std::wstring>      titles_;
    std::vector<std::wstring>      paths_;
    size_t                         selected_ = 0;
    std::function<void(size_t)>    on_commit_;
};

} // namespace qt::ui
