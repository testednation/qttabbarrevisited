// QTTabBar Native Owner-Drawn Double-Buffered Tab Strip Implementation

#include "tab_strip.h"
#include "qt/qt_version.h"
#include "qt/qt_i18n.h"
#include <windowsx.h>
#include <algorithm>
#include <cmath>

namespace qt::ui {

namespace {
enum : UINT {
    kCmdTabClose = 31001,
    kCmdTabCloseOthers,
    kCmdTabCloseLeft,
    kCmdTabCloseRight,
    kCmdTabLock,
    kCmdTabClone,
    kCmdTabTearOff,
    kCmdTabCopyPath,
    kCmdTabUpLevel,
    kCmdTabSortName,
    kCmdTabSortPath,
    kCmdTabRestoreClosed,
    kCmdTabOptions,
};
} // namespace

TabStripControl::TabStripControl() = default;

TabStripControl::~TabStripControl() {
    Destroy();
}

bool TabStripControl::Create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h) {
    EnsureGdiPlus();
    hinst_ = hinst;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kTabStripClass;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(0, ipc::kTabStripClass, L"",
                            WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            x, y, w, h, parent, nullptr, hinst, this);
    if (!hwnd_) return false;

    dpi_         = GetWindowDpiSafe(hwnd_);
    font_normal_ = CreateUiFont(9, dpi_, false);
    font_bold_   = CreateUiFont(9, dpi_, true);
    return true;
}

void TabStripControl::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_normal_) { DeleteObject(font_normal_); font_normal_ = nullptr; }
    if (font_bold_)   { DeleteObject(font_bold_);   font_bold_   = nullptr; }
}

void TabStripControl::SetModel(TabBarModel* model) {
    model_ = model;
    Refresh();
}

void TabStripControl::SetDarkMode(bool dark) {
    palette_ = MakePalette(dark);
    Refresh();
}

void TabStripControl::SetFilterQuery(const std::wstring& query) {
    filter_query_ = query;
    Refresh();
}

void TabStripControl::Refresh() {
    if (!hwnd_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    ComputeLayout(rc.right - rc.left);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int TabStripControl::DesiredHeight(int avail_width) const {
    const auto& cfg = GetConfig();
    int row_h = ScaleDpi(cfg.skin.tab_height, dpi_);
    int pad_v = ScaleDpi(4, dpi_);
    if (!model_ || model_->Count() == 0) return row_h + pad_v * 2;
    if (!cfg.tabs.multiple_tab_rows) return row_h + pad_v * 2;

    int min_w = ScaleDpi(cfg.skin.tab_min_width, dpi_);
    int per_row = std::max(1, (avail_width - ScaleDpi(38, dpi_)) / std::max(1, min_w));
    int rows = static_cast<int>((model_->Count() + static_cast<size_t>(per_row) - 1) / static_cast<size_t>(per_row));
    rows = std::max(1, std::min(rows, 4));
    return rows * (row_h + ScaleDpi(2, dpi_)) + pad_v * 2;
}

void TabStripControl::ComputeLayout(int width) {
    rects_.clear();
    visible_indices_.clear();
    plus_rect_ = RECT{};
    if (!model_ || width <= 0) return;

    visible_indices_ = model_->FilterTabs(filter_query_);
    const auto& cfg = GetConfig();
    int tab_h  = ScaleDpi(cfg.skin.tab_height, dpi_);
    int min_w  = ScaleDpi(cfg.skin.tab_min_width, dpi_);
    int max_w  = ScaleDpi(cfg.skin.tab_max_width, dpi_);
    int gap    = ScaleDpi(3, dpi_);
    int pad_x  = ScaleDpi(6, dpi_);
    int pad_y  = ScaleDpi(4, dpi_);
    int plus_w = cfg.tabs.need_plus_button ? ScaleDpi(28, dpi_) : 0;

    int usable_w = std::max(min_w, width - pad_x * 2 - plus_w - gap);
    int n = static_cast<int>(visible_indices_.size());
    int tab_w = max_w;
    if (n > 0) {
        if (cfg.skin.fixed_width_tabs) {
            tab_w = std::min(max_w, std::max(min_w, max_w));
        } else {
            int ideal = (usable_w - gap * (n - 1)) / n;
            tab_w = std::min(max_w, std::max(min_w, ideal));
        }
    }

    int x = pad_x;
    int y = pad_y;
    int row = 0;
    int close_sz = ScaleDpi(16, dpi_);

    rects_.reserve(visible_indices_.size());
    for (int i = 0; i < n; ++i) {
        if (cfg.tabs.multiple_tab_rows && i > 0 && x + tab_w > width - pad_x - plus_w) {
            x = pad_x;
            y += tab_h + ScaleDpi(2, dpi_);
            ++row;
        }
        TabVisualRect vr{};
        vr.row = row;
        vr.tab_rect = {x, y, x + tab_w, y + tab_h};
        vr.close_rect = {
            vr.tab_rect.right - close_sz - ScaleDpi(6, dpi_),
            vr.tab_rect.top + (tab_h - close_sz) / 2,
            vr.tab_rect.right - ScaleDpi(6, dpi_),
            vr.tab_rect.top + (tab_h + close_sz) / 2
        };
        rects_.push_back(vr);
        x += tab_w + gap;
    }

    if (cfg.tabs.need_plus_button) {
        int py = y + (tab_h - ScaleDpi(24, dpi_)) / 2;
        plus_rect_ = {x + ScaleDpi(2, dpi_), py, x + ScaleDpi(26, dpi_), py + ScaleDpi(24, dpi_)};
    }
}

int TabStripControl::HitTestTab(POINT pt, bool* out_on_close) const {
    if (out_on_close) *out_on_close = false;
    for (size_t i = 0; i < rects_.size(); ++i) {
        if (PtInRect(&rects_[i].tab_rect, pt)) {
            if (out_on_close && GetConfig().tabs.show_close_buttons &&
                PtInRect(&rects_[i].close_rect, pt)) {
                *out_on_close = true;
            }
            return static_cast<int>(i);
        }
    }
    return -1;
}

void TabStripControl::Paint(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, bmp);

    {
        Gdiplus::Graphics g(memDC);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // Background
        Gdiplus::SolidBrush bgBr(ToGpColor(palette_.rebar_bg));
        g.FillRectangle(&bgBr, 0, 0, w, h);

        // Bottom hairline divider
        Gdiplus::Pen divPen(ToGpColor(palette_.divider), 1.0f);
        g.DrawLine(&divPen, 0.0f, static_cast<float>(h - 1), static_cast<float>(w), static_cast<float>(h - 1));

        const auto& cfg = GetConfig();
        bool alt_down = (GetKeyState(VK_MENU) & 0x8000) != 0;

        for (size_t vi = 0; vi < rects_.size() && model_; ++vi) {
            size_t model_idx = visible_indices_[vi];
            const TabEntry* tab = model_->TabAt(model_idx);
            if (!tab) continue;

            const RECT& tr = rects_[vi].tab_rect;
            bool is_active = (model_idx == model_->ActiveIndex());
            bool is_hover  = (static_cast<int>(vi) == hover_tab_);

            COLORREF fill_col = is_active ? palette_.tab_active_bg
                                          : (is_hover ? palette_.tab_hover_bg : palette_.tab_inactive_bg);
            Gdiplus::SolidBrush tabBr(ToGpColor(fill_col));
            FillTopRoundedRect(g, static_cast<float>(tr.left), static_cast<float>(tr.top),
                               static_cast<float>(tr.right - tr.left),
                               static_cast<float>(tr.bottom - tr.top),
                               static_cast<float>(ScaleDpi(6, dpi_)), tabBr);

            // Border for active/hover tabs
            Gdiplus::Pen borderPen(ToGpColor(is_active ? palette_.tab_border : palette_.divider), 1.0f);
            StrokeRoundedRect(g, static_cast<float>(tr.left) + 0.5f, static_cast<float>(tr.top) + 0.5f,
                              static_cast<float>(tr.right - tr.left) - 1.0f,
                              static_cast<float>(tr.bottom - tr.top) - 1.0f,
                              static_cast<float>(ScaleDpi(6, dpi_)), borderPen);

            // Fluent accent bar along top of active tab
            if (is_active) {
                Gdiplus::SolidBrush accBr(ToGpColor(palette_.accent));
                FillRoundedRect(g, static_cast<float>(tr.left + ScaleDpi(8, dpi_)),
                                static_cast<float>(tr.top + 1),
                                static_cast<float>(tr.right - tr.left - ScaleDpi(16, dpi_)),
                                static_cast<float>(ScaleDpi(3, dpi_)), 1.5f, accBr);
            }

            int content_x = tr.left + ScaleDpi(8, dpi_);
            int icon_sz   = ScaleDpi(14, dpi_);
            int icon_y    = tr.top + ((tr.bottom - tr.top) - icon_sz) / 2;

            // Folder icon
            if (cfg.tabs.show_folder_icon) {
                DrawVectorIcon(g, VectorIcon::Folder,
                               static_cast<float>(content_x), static_cast<float>(icon_y),
                               static_cast<float>(icon_sz),
                               ToGpColor(palette_.text_secondary), ToGpColor(palette_.folder_amber));
                content_x += icon_sz + ScaleDpi(6, dpi_);
            }

            // Lock badge
            if (tab->locked) {
                int lock_sz = ScaleDpi(12, dpi_);
                DrawVectorIcon(g, VectorIcon::Lock,
                               static_cast<float>(content_x),
                               static_cast<float>(tr.top + ((tr.bottom - tr.top) - lock_sz) / 2),
                               static_cast<float>(lock_sz),
                               ToGpColor(palette_.lock_gold), ToGpColor(palette_.lock_gold));
                content_x += lock_sz + ScaleDpi(4, dpi_);
            }

            // Close button visibility
            bool show_close = cfg.tabs.show_close_buttons && !tab->locked;
            if (show_close && cfg.tabs.close_btns_on_hover && !is_hover && !is_active) show_close = false;
            if (show_close && cfg.tabs.close_btns_with_alt && !alt_down) show_close = false;

            int text_right = show_close ? (rects_[vi].close_rect.left - ScaleDpi(4, dpi_))
                                        : (tr.right - ScaleDpi(8, dpi_));

            // Title text (Win32 ClearType DrawTextW for crisp subpixel rendering)
            RECT text_rc = {content_x, tr.top, std::max(content_x, text_right), tr.bottom};
            SetBkMode(memDC, TRANSPARENT);
            SetTextColor(memDC, is_active ? palette_.text_primary
                                          : (is_hover ? palette_.text_primary : palette_.text_secondary));
            HGDIOBJ oldFont = SelectObject(memDC, (is_active && cfg.skin.active_tab_in_bold) ? font_bold_ : font_normal_);
            std::wstring title = tab->EffectiveTitle();
            UINT dt_flags = DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
            if (cfg.skin.tab_text_centered) dt_flags |= DT_CENTER;
            DrawTextW(memDC, title.c_str(), static_cast<int>(title.size()), &text_rc, dt_flags);
            SelectObject(memDC, oldFont);

            // Close button glyph
            if (show_close) {
                const RECT& cr = rects_[vi].close_rect;
                bool chov = is_hover && hover_close_;
                if (chov) {
                    Gdiplus::SolidBrush cbg(ToGpColor(palette_.danger, 220));
                    FillRoundedRect(g, static_cast<float>(cr.left), static_cast<float>(cr.top),
                                    static_cast<float>(cr.right - cr.left),
                                    static_cast<float>(cr.bottom - cr.top), 3.0f, cbg);
                }
                DrawVectorIcon(g, VectorIcon::Close,
                               static_cast<float>(cr.left + 2), static_cast<float>(cr.top + 2),
                               static_cast<float>((cr.right - cr.left) - 4),
                               chov ? Gdiplus::Color(255, 255, 255, 255) : ToGpColor(palette_.text_muted));
            }
        }

        // Drag insertion marker
        if (dragging_ && drag_target_ >= 0 && drag_target_ < static_cast<int>(rects_.size())) {
            const RECT& dr = rects_[static_cast<size_t>(drag_target_)].tab_rect;
            Gdiplus::SolidBrush insBr(ToGpColor(palette_.accent));
            g.FillRectangle(&insBr, dr.left - 2, dr.top + 2, 3, (dr.bottom - dr.top) - 4);
        }

        // "+" New Tab button
        if (cfg.tabs.need_plus_button && plus_rect_.right > plus_rect_.left) {
            if (hover_plus_) {
                Gdiplus::SolidBrush pbg(ToGpColor(palette_.button_hover));
                FillRoundedRect(g, static_cast<float>(plus_rect_.left), static_cast<float>(plus_rect_.top),
                                static_cast<float>(plus_rect_.right - plus_rect_.left),
                                static_cast<float>(plus_rect_.bottom - plus_rect_.top), 4.0f, pbg);
            }
            float ps = static_cast<float>(ScaleDpi(14, dpi_));
            float px = plus_rect_.left + ((plus_rect_.right - plus_rect_.left) - ps) * 0.5f;
            float py = plus_rect_.top + ((plus_rect_.bottom - plus_rect_.top) - ps) * 0.5f;
            DrawVectorIcon(g, VectorIcon::Plus, px, py, ps, ToGpColor(palette_.text_primary));
        }
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

void TabStripControl::ShowTabContextMenu(int tab_idx, POINT screen_pt) {
    if (!model_) return;
    HMENU hMenu = CreatePopupMenu();
    const auto& i18n = Localization::Instance();

    if (tab_idx >= 0 && tab_idx < static_cast<int>(visible_indices_.size())) {
        size_t midx = visible_indices_[static_cast<size_t>(tab_idx)];
        const TabEntry* t = model_->TabAt(midx);
        AppendMenuW(hMenu, MF_STRING, kCmdTabClose,       i18n.Get("TabBar_Menu", 0, L"Close").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabCloseOthers, i18n.Get("TabBar_Menu", 1, L"Close Others").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabCloseLeft,   i18n.Get("TabBar_Menu", 2, L"Close Left").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabCloseRight,  i18n.Get("TabBar_Menu", 3, L"Close Right").c_str());
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hMenu, MF_STRING | (t && t->locked ? MF_CHECKED : 0), kCmdTabLock,
                    i18n.Get("TabBar_Menu", 4, L"Lock Tab").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabClone,       i18n.Get("TabBar_Menu", 5, L"Clone Tab").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabTearOff,     i18n.Get("TabBar_Menu", 6, L"Tear Off Window").c_str());
        AppendMenuW(hMenu, MF_STRING, kCmdTabUpLevel,     L"Up One Level");
        AppendMenuW(hMenu, MF_STRING, kCmdTabCopyPath,    i18n.Get("TabBar_Menu", 7, L"Copy Path").c_str());
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(hMenu, MF_STRING, kCmdTabRestoreClosed, L"Restore Last Closed Tab");
    AppendMenuW(hMenu, MF_STRING, kCmdTabSortName,      L"Sort Tabs by Name");
    AppendMenuW(hMenu, MF_STRING, kCmdTabSortPath,      L"Sort Tabs by Path");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, kCmdTabOptions,       L"QTTabBar Options...");

    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen_pt.x, screen_pt.y, 0, hwnd_, nullptr);
    DestroyMenu(hMenu);

    int midx = (tab_idx >= 0 && tab_idx < static_cast<int>(visible_indices_.size()))
                   ? static_cast<int>(visible_indices_[static_cast<size_t>(tab_idx)])
                   : -1;
    if (!on_action || cmd == 0) return;
    switch (cmd) {
        case kCmdTabClose:         on_action(BindAction::CloseTab, midx); break;
        case kCmdTabCloseOthers:   on_action(BindAction::CloseAllButThis, midx); break;
        case kCmdTabCloseLeft:     on_action(BindAction::CloseLeftTab, midx); break;
        case kCmdTabCloseRight:    on_action(BindAction::CloseRightTab, midx); break;
        case kCmdTabLock:          on_action(BindAction::LockTab, midx); break;
        case kCmdTabClone:         on_action(BindAction::CloneTab, midx); break;
        case kCmdTabTearOff:       on_action(BindAction::TearOffTab, midx); break;
        case kCmdTabCopyPath:      on_action(BindAction::CopyTabPath, midx); break;
        case kCmdTabUpLevel:       on_action(BindAction::UpOneLevelTab, midx); break;
        case kCmdTabRestoreClosed: on_action(BindAction::RestoreLastClosed, -1); break;
        case kCmdTabSortName:      on_action(BindAction::SortTabsByName, -1); break;
        case kCmdTabSortPath:      on_action(BindAction::SortTabsByPath, -1); break;
        case kCmdTabOptions:       on_action(BindAction::ShowOptions, -1); break;
        default: break;
    }
}

LRESULT CALLBACK TabStripControl::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    TabStripControl* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<TabStripControl*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<TabStripControl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT TabStripControl::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            ComputeLayout(LOWORD(lp));
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            Paint(hdc, rc);
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_PRINTCLIENT: {
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            Paint(reinterpret_cast<HDC>(wp), rc);
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!tracking_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                tracking_ = true;
            }
            if (drag_tab_ >= 0) {
                if (!dragging_ && (std::abs(pt.x - drag_start_.x) > 6 || std::abs(pt.y - drag_start_.y) > 6)) {
                    dragging_ = true;
                }
                if (dragging_) {
                    int target = HitTestTab(pt);
                    if (target != drag_target_) {
                        drag_target_ = target;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                    return 0;
                }
            }
            bool on_close = false;
            int hit = HitTestTab(pt, &on_close);
            bool on_plus = (GetConfig().tabs.need_plus_button && PtInRect(&plus_rect_, pt) != 0);
            if (hit != hover_tab_ || on_close != hover_close_ || on_plus != hover_plus_) {
                hover_tab_   = hit;
                hover_close_ = on_close;
                hover_plus_  = on_plus;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tracking_    = false;
            hover_tab_   = -1;
            hover_close_ = false;
            hover_plus_  = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (GetConfig().tabs.need_plus_button && PtInRect(&plus_rect_, pt)) {
                if (on_open_new_tab) on_open_new_tab(GetConfig().window.default_location);
                else if (on_action)  on_action(BindAction::NewTab, -1);
                return 0;
            }
            bool on_close = false;
            int hit = HitTestTab(pt, &on_close);
            if (hit >= 0 && model_) {
                int midx = static_cast<int>(visible_indices_[static_cast<size_t>(hit)]);
                if (on_close) {
                    if (on_action) on_action(BindAction::CloseTab, midx);
                    return 0;
                }
                if (GetKeyState(VK_CONTROL) & 0x8000) {
                    if (on_action) on_action(BindAction::LockTab, midx);
                    return 0;
                }
                model_->ActivateTab(static_cast<size_t>(midx));
                if (on_tab_activated) on_tab_activated(static_cast<size_t>(midx));
                drag_tab_    = hit;
                drag_target_ = hit;
                drag_start_  = pt;
                SetCapture(hwnd_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (drag_tab_ >= 0) {
                ReleaseCapture();
                if (dragging_ && model_ && drag_target_ >= 0 && drag_target_ != drag_tab_) {
                    size_t from = visible_indices_[static_cast<size_t>(drag_tab_)];
                    size_t to   = visible_indices_[static_cast<size_t>(drag_target_)];
                    model_->MoveTab(from, to);
                    Refresh();
                }
                drag_tab_    = -1;
                drag_target_ = -1;
                dragging_    = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MBUTTONUP: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int hit = HitTestTab(pt);
            if (hit >= 0 && model_) {
                int midx = static_cast<int>(visible_indices_[static_cast<size_t>(hit)]);
                if (on_action) on_action(BindAction::CloseTab, midx);
            } else {
                if (on_action) on_action(BindAction::RestoreLastClosed, -1);
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int hit = HitTestTab(pt);
            if (hit >= 0 && model_) {
                int midx = static_cast<int>(visible_indices_[static_cast<size_t>(hit)]);
                if (on_action) on_action(BindAction::UpOneLevelTab, midx);
            } else {
                if (on_action) on_action(BindAction::NewTab, -1);
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            int hit = HitTestTab(pt);
            POINT scr = pt;
            ClientToScreen(hwnd_, &scr);
            ShowTabContextMenu(hit, scr);
            return 0;
        }
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace qt::ui
