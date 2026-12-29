// QTTabBar Native Owner-Drawn Double-Buffered Tab Strip Control

#pragma once

#include <windows.h>
#include <functional>
#include <vector>
#include "qt/qt_tab_model.h"
#include "qt/qt_config.h"
#include "theme.h"

namespace qt::ui {

struct TabVisualRect {
    RECT tab_rect{};
    RECT close_rect{};
    int  row = 0;
};

class TabStripControl {
public:
    TabStripControl();
    ~TabStripControl();

    bool Create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h);
    void Destroy();
    HWND Hwnd() const { return hwnd_; }

    void SetModel(TabBarModel* model);
    void SetDarkMode(bool dark);
    void SetFilterQuery(const std::wstring& query);
    void Refresh();

    int DesiredHeight(int avail_width) const;

    // Callbacks to host (Explorer band or standalone showcase)
    std::function<void(size_t index)>                  on_tab_activated;
    std::function<void(const std::wstring& path)>      on_open_new_tab;
    std::function<void(BindAction action, int tab_idx)>on_action;
    std::function<void(int tab_idx, POINT screen_pt)>  on_tab_hover_sdt;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void ComputeLayout(int width);
    void Paint(HDC hdc, const RECT& rc);
    void ShowTabContextMenu(int tab_idx, POINT screen_pt);
    int  HitTestTab(POINT pt, bool* out_on_close = nullptr) const;

    HWND                      hwnd_        = nullptr;
    HINSTANCE                 hinst_       = nullptr;
    TabBarModel*              model_       = nullptr;
    UiPalette                 palette_     = MakePalette(false);
    UINT                      dpi_         = 96;
    HFONT                     font_normal_ = nullptr;
    HFONT                     font_bold_   = nullptr;

    std::wstring              filter_query_;
    std::vector<size_t>       visible_indices_;
    std::vector<TabVisualRect>rects_;
    RECT                      plus_rect_{};

    int                       hover_tab_   = -1;
    bool                      hover_close_ = false;
    bool                      hover_plus_  = false;
    int                       drag_tab_    = -1;
    int                       drag_target_ = -1;
    POINT                     drag_start_{};
    bool                      dragging_    = false;
    bool                      tracking_    = false;
};

} // namespace qt::ui
