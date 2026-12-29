// QTTabBar Native Owner-Drawn ButtonBar Control Implementation

#include "button_bar.h"
#include "qt/qt_version.h"
#include "qt/qt_i18n.h"
#include <windowsx.h>
#include <algorithm>

namespace qt::ui {

namespace {
constexpr UINT kFilterEditId = 41001;

VectorIcon IconForButton(int32_t id) {
    switch (id) {
        case BII_NAVIGATION_BACK:      return VectorIcon::Back;
        case BII_NAVIGATION_FWRD:      return VectorIcon::Forward;
        case BII_GROUP:                return VectorIcon::Groups;
        case BII_RECENTTAB:            return VectorIcon::Recent;
        case BII_APPLICATIONLAUNCHER:  return VectorIcon::Apps;
        case BII_NEWWINDOW:            return VectorIcon::NewWindow;
        case BII_CLONE:                return VectorIcon::Clone;
        case BII_LOCK:                 return VectorIcon::Lock;
        case BII_MISCTOOL:             return VectorIcon::Copy;
        case BII_TOPMOST:              return VectorIcon::TopMost;
        case BII_CLOSE_CURRENT:        return VectorIcon::Close;
        case BII_CLOSE_ALLBUTCURRENT:  return VectorIcon::CloseOthers;
        case BII_CLOSE_WINDOW:         return VectorIcon::Close;
        case BII_CLOSE_LEFT:           return VectorIcon::Back;
        case BII_CLOSE_RIGHT:          return VectorIcon::Forward;
        case BII_GOUPONELEVEL:         return VectorIcon::UpLevel;
        case BII_REFRESH_SHELLBROWSER: return VectorIcon::Refresh;
        case BII_SHELLSEARCH:          return VectorIcon::Search;
        case BII_WINDOWOPACITY:        return VectorIcon::Opacity;
        case BII_OPTION:               return VectorIcon::Options;
        default:                       return VectorIcon::Hash;
    }
}

bool HasDropdownForButton(int32_t id) {
    return id == BII_GROUP || id == BII_RECENTTAB || id == BII_APPLICATIONLAUNCHER ||
           id == BII_MISCTOOL || id == BII_WINDOWOPACITY;
}

} // namespace

ButtonBarControl::ButtonBarControl() = default;

ButtonBarControl::~ButtonBarControl() {
    Destroy();
}

bool ButtonBarControl::Create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h) {
    EnsureGdiPlus();
    hinst_ = hinst;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kButtonBarClass;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(0, ipc::kButtonBarClass, L"",
                            WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            x, y, w, h, parent, nullptr, hinst, this);
    if (!hwnd_) return false;

    dpi_        = GetWindowDpiSafe(hwnd_);
    font_       = CreateUiFont(9, dpi_, false);
    edit_brush_ = CreateSolidBrush(palette_.surface_input);

    filter_edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                   WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                   0, 0, ScaleDpi(150, dpi_), ScaleDpi(22, dpi_),
                                   hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFilterEditId)),
                                   hinst, nullptr);
    if (filter_edit_) {
        SendMessageW(filter_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        SendMessageW(filter_edit_, 0x1501 /*EM_SETCUEBANNER*/, TRUE,
                     reinterpret_cast<LPARAM>(L"Filter tabs..."));
    }

    RebuildButtons(w);
    return true;
}

void ButtonBarControl::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        filter_edit_ = nullptr;
    }
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (edit_brush_) { DeleteObject(edit_brush_); edit_brush_ = nullptr; }
}

void ButtonBarControl::SetDarkMode(bool dark) {
    palette_ = MakePalette(dark);
    if (edit_brush_) DeleteObject(edit_brush_);
    edit_brush_ = CreateSolidBrush(palette_.surface_input);
    Refresh();
}

void ButtonBarControl::SetTopMostState(bool topmost) {
    topmost_ = topmost;
    Refresh();
}

void ButtonBarControl::SetLockedState(bool locked) {
    locked_ = locked;
    Refresh();
}

void ButtonBarControl::SetClockText(const std::wstring& text) {
    clock_text_ = text;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ButtonBarControl::FocusFilterBox() {
    if (filter_edit_) {
        SetFocus(filter_edit_);
        SendMessageW(filter_edit_, EM_SETSEL, 0, -1);
    }
}

int ButtonBarControl::DesiredHeight() const {
    return ScaleDpi(GetConfig().bbar.large_buttons ? 34 : 28, dpi_);
}

void ButtonBarControl::Refresh() {
    if (!hwnd_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    RebuildButtons(rc.right - rc.left);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ButtonBarControl::RebuildButtons(int width) {
    buttons_.clear();
    if (!hwnd_ || width <= 0) return;

    const auto& cfg = GetConfig();
    int h = DesiredHeight();
    int pad_x = ScaleDpi(6, dpi_);
    int btn_h = h - ScaleDpi(6, dpi_);
    int btn_y = (h - btn_h) / 2;
    int icon_sz = ScaleDpi(15, dpi_);
    int x = pad_x;

    bool has_filter = false;
    RECT filter_rc{};

    HDC hdc = GetDC(hwnd_);
    HGDIOBJ oldF = hdc ? SelectObject(hdc, font_) : nullptr;

    for (int32_t id : cfg.bbar.button_indexes) {
        if (id == BII_FILTERBAR) {
            has_filter = true;
            continue; // Placed right-aligned
        }
        if (id == BII_SEPARATOR) {
            ToolbarButtonVisual sep{};
            sep.button_id = BII_SEPARATOR;
            sep.rect = {x + ScaleDpi(3, dpi_), btn_y + ScaleDpi(4, dpi_),
                        x + ScaleDpi(5, dpi_), btn_y + btn_h - ScaleDpi(4, dpi_)};
            buttons_.push_back(sep);
            x += ScaleDpi(8, dpi_);
            continue;
        }

        ToolbarButtonVisual bv{};
        bv.button_id    = id;
        bv.icon         = IconForButton(id);
        bv.has_dropdown = HasDropdownForButton(id);
        bv.toggled      = (id == BII_TOPMOST && topmost_) || (id == BII_LOCK && locked_);

        bool show_label = cfg.bbar.show_button_labels &&
                          (id == BII_GROUP || id == BII_RECENTTAB || id == BII_APPLICATIONLAUNCHER ||
                           id == BII_OPTION || id == BII_MISCTOOL);
        if (show_label) {
            bv.label = Localization::Instance().Get("ButtonBar_BtnName",
                                                    static_cast<size_t>(std::max(0, id)),
                                                    ButtonIndexName(id));
        }

        int w_btn = icon_sz + ScaleDpi(14, dpi_);
        if (!bv.label.empty() && hdc) {
            SIZE sz{};
            GetTextExtentPoint32W(hdc, bv.label.c_str(), static_cast<int>(bv.label.size()), &sz);
            w_btn += sz.cx + ScaleDpi(6, dpi_);
        }
        if (bv.has_dropdown) {
            w_btn += ScaleDpi(10, dpi_);
        }

        if (x + w_btn > width - ScaleDpi(180, dpi_)) break;

        bv.rect = {x, btn_y, x + w_btn, btn_y + btn_h};
        buttons_.push_back(std::move(bv));
        x += w_btn + ScaleDpi(2, dpi_);
    }

    if (hdc) {
        SelectObject(hdc, oldF);
        ReleaseDC(hwnd_, hdc);
    }

    if (filter_edit_) {
        if (has_filter && width > ScaleDpi(240, dpi_)) {
            int clock_w = clock_text_.empty() ? 0 : ScaleDpi(74, dpi_);
            int fw = ScaleDpi(155, dpi_);
            int fh = ScaleDpi(22, dpi_);
            int fx = width - pad_x - fw - clock_w;
            int fy = (h - fh) / 2;
            filter_rc = {fx, fy, fx + fw, fy + fh};
            SetWindowPos(filter_edit_, nullptr, filter_rc.left, filter_rc.top, fw, fh,
                         SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(filter_edit_, SW_HIDE);
        }
    }
}

int ButtonBarControl::HitTest(POINT pt) const {
    for (size_t i = 0; i < buttons_.size(); ++i) {
        if (buttons_[i].button_id == BII_SEPARATOR) continue;
        if (PtInRect(&buttons_[i].rect, pt)) return static_cast<int>(i);
    }
    return -1;
}

void ButtonBarControl::Paint(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, bmp);

    {
        Gdiplus::Graphics g(memDC);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Gdiplus::SolidBrush bgBr(ToGpColor(palette_.rebar_bg));
        g.FillRectangle(&bgBr, 0, 0, w, h);

        Gdiplus::Pen divPen(ToGpColor(palette_.divider), 1.0f);
        g.DrawLine(&divPen, 0.0f, static_cast<float>(h - 1), static_cast<float>(w), static_cast<float>(h - 1));

        float icon_sz = static_cast<float>(ScaleDpi(15, dpi_));

        for (size_t i = 0; i < buttons_.size(); ++i) {
            const auto& b = buttons_[i];
            if (b.button_id == BII_SEPARATOR) {
                g.DrawLine(&divPen, static_cast<float>(b.rect.left), static_cast<float>(b.rect.top),
                           static_cast<float>(b.rect.left), static_cast<float>(b.rect.bottom));
                continue;
            }

            bool hov = (static_cast<int>(i) == hover_idx_);
            bool prs = (static_cast<int>(i) == press_idx_);
            if (prs || hov || b.toggled) {
                COLORREF fill = prs ? palette_.button_pressed
                                    : (b.toggled ? palette_.tab_active_bg : palette_.button_hover);
                Gdiplus::SolidBrush bbr(ToGpColor(fill));
                FillRoundedRect(g, static_cast<float>(b.rect.left), static_cast<float>(b.rect.top),
                                static_cast<float>(b.rect.right - b.rect.left),
                                static_cast<float>(b.rect.bottom - b.rect.top), 4.0f, bbr);
                if (b.toggled) {
                    Gdiplus::Pen ap(ToGpColor(palette_.accent), 1.2f);
                    StrokeRoundedRect(g, static_cast<float>(b.rect.left) + 0.5f,
                                      static_cast<float>(b.rect.top) + 0.5f,
                                      static_cast<float>(b.rect.right - b.rect.left) - 1.0f,
                                      static_cast<float>(b.rect.bottom - b.rect.top) - 1.0f, 4.0f, ap);
                }
            }

            float ix = static_cast<float>(b.rect.left + ScaleDpi(7, dpi_));
            float iy = b.rect.top + ((b.rect.bottom - b.rect.top) - icon_sz) * 0.5f;
            Gdiplus::Color ic = b.toggled ? ToGpColor(palette_.accent) : ToGpColor(palette_.text_primary);
            DrawVectorIcon(g, b.icon, ix, iy, icon_sz, ic, ToGpColor(palette_.accent));

            int cx = b.rect.left + ScaleDpi(7, dpi_) + static_cast<int>(icon_sz);
            if (!b.label.empty()) {
                RECT tr = {cx + ScaleDpi(5, dpi_), b.rect.top,
                           b.rect.right - (b.has_dropdown ? ScaleDpi(12, dpi_) : ScaleDpi(4, dpi_)),
                           b.rect.bottom};
                SetBkMode(memDC, TRANSPARENT);
                SetTextColor(memDC, palette_.text_primary);
                HGDIOBJ oldF = SelectObject(memDC, font_);
                DrawTextW(memDC, b.label.c_str(), static_cast<int>(b.label.size()),
                          &tr, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                SelectObject(memDC, oldF);
            }

            if (b.has_dropdown) {
                float cs = static_cast<float>(ScaleDpi(9, dpi_));
                DrawVectorIcon(g, VectorIcon::ChevronDown,
                               static_cast<float>(b.rect.right - ScaleDpi(12, dpi_)),
                               b.rect.top + ((b.rect.bottom - b.rect.top) - cs) * 0.5f,
                               cs, ToGpColor(palette_.text_muted));
            }
        }

        // Right-aligned live QTClock plugin readout (if loaded)
        if (!clock_text_.empty()) {
            RECT clk_rc = {w - ScaleDpi(72, dpi_), 0, w - ScaleDpi(8, dpi_), h};
            SetBkMode(memDC, TRANSPARENT);
            SetTextColor(memDC, palette_.text_secondary);
            HGDIOBJ oldF = SelectObject(memDC, font_);
            DrawTextW(memDC, clock_text_.c_str(), static_cast<int>(clock_text_.size()),
                      &clk_rc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(memDC, oldF);
        }
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK ButtonBarControl::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ButtonBarControl* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<ButtonBarControl*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ButtonBarControl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT ButtonBarControl::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            RebuildButtons(LOWORD(lp));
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

        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, palette_.text_primary);
            SetBkColor(hdc, palette_.surface_input);
            return reinterpret_cast<LRESULT>(edit_brush_);
        }

        case WM_COMMAND:
            if (LOWORD(wp) == kFilterEditId && HIWORD(wp) == EN_CHANGE && filter_edit_) {
                wchar_t buf[256] = {};
                GetWindowTextW(filter_edit_, buf, 256);
                if (on_filter_changed) on_filter_changed(buf);
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!tracking_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                tracking_ = true;
            }
            int hit = HitTest(pt);
            if (hit != hover_idx_) {
                hover_idx_ = hit;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tracking_  = false;
            hover_idx_ = -1;
            press_idx_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            press_idx_ = HitTest(pt);
            if (press_idx_ >= 0) SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (press_idx_ >= 0) {
                ReleaseCapture();
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                int hit = HitTest(pt);
                int idx = press_idx_;
                press_idx_ = -1;
                InvalidateRect(hwnd_, nullptr, FALSE);
                if (hit == idx && on_button_click) {
                    const auto& b = buttons_[static_cast<size_t>(idx)];
                    POINT pop{b.rect.left, b.rect.bottom + 2};
                    ClientToScreen(hwnd_, &pop);
                    on_button_click(b.button_id, pop);
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace qt::ui
