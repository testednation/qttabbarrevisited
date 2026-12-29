// QTTabBar Native Floating Popups Implementation

#include "popups.h"
#include "qt/qt_config.h"
#include "qt/qt_encoding.h"
#include "qt/qt_log.h"
#include "qt/qt_version.h"
#include "../shell/shell_browser.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdio>

namespace qt::ui {

namespace {

std::wstring FormatSize(uint64_t bytes) {
    wchar_t buf[64];
    if (bytes < 1024) swprintf(buf, 64, L"%llu B", static_cast<unsigned long long>(bytes));
    else if (bytes < 1024 * 1024) swprintf(buf, 64, L"%.1f KB", bytes / 1024.0);
    else if (bytes < 1024ULL * 1024 * 1024) swprintf(buf, 64, L"%.2f MB", bytes / (1024.0 * 1024.0));
    else swprintf(buf, 64, L"%.2f GB", bytes / (1024.0 * 1024.0 * 1024.0));
    return buf;
}

std::wstring GetFileExtLower(const std::wstring& path) {
    size_t dot = path.rfind(L'.');
    if (dot == std::wstring::npos) return {};
    return ToLowerW(path.substr(dot));
}

bool ContainsExt(const std::vector<std::wstring>& list, const std::wstring& ext) {
    for (const auto& e : list) {
        if (ToLowerW(e) == ext) return true;
    }
    return false;
}

POINT ClampToMonitor(POINT pt, int w, int h) {
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(mon, &mi)) {
        if (pt.x + w > mi.rcWork.right)  pt.x = mi.rcWork.right - w - 8;
        if (pt.y + h > mi.rcWork.bottom) pt.y = mi.rcWork.bottom - h - 8;
        if (pt.x < mi.rcWork.left)       pt.x = mi.rcWork.left + 8;
        if (pt.y < mi.rcWork.top)        pt.y = mi.rcWork.top + 8;
    }
    return pt;
}

} // namespace

// ============================================================================
// PreviewTooltipWnd
// ============================================================================
PreviewTooltipWnd::PreviewTooltipWnd() = default;

PreviewTooltipWnd::~PreviewTooltipWnd() {
    Hide();
    if (image_) { delete image_; image_ = nullptr; }
    if (font_mono_) DeleteObject(font_mono_);
    if (font_ui_) DeleteObject(font_ui_);
}

void PreviewTooltipWnd::Hide() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (image_) {
        delete image_;
        image_ = nullptr;
    }
}

bool PreviewTooltipWnd::ShowForFile(HINSTANCE hinst, const std::wstring& file_path,
                                    POINT anchor, bool dark) {
    Hide();
    EnsureGdiPlus();
    palette_ = MakePalette(dark);

    const auto& cfg = GetConfig();
    std::wstring ext = GetFileExtLower(file_path);
    title_ = TabBarModel::ExtractFolderName(file_path);
    text_body_.clear();
    meta_footer_.clear();

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    uint64_t fsize = 0;
    if (GetFileAttributesExW(file_path.c_str(), GetFileExInfoStandard, &fad)) {
        fsize = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
    }

    int win_w = 420;
    int win_h = 260;

    if (ContainsExt(cfg.tips.image_ext, ext)) {
        auto* bmp = Gdiplus::Bitmap::FromFile(file_path.c_str());
        if (bmp && bmp->GetLastStatus() == Gdiplus::Ok) {
            image_ = bmp;
            UINT iw = bmp->GetWidth();
            UINT ih = bmp->GetHeight();
            double scale = std::min(static_cast<double>(cfg.tips.preview_max_width) / std::max(1u, iw),
                                    static_cast<double>(cfg.tips.preview_max_height) / std::max(1u, ih));
            if (scale > 1.0) scale = 1.0;
            win_w = std::max(240, static_cast<int>(iw * scale) + 24);
            win_h = std::max(140, static_cast<int>(ih * scale) + 64);
            meta_footer_ = std::to_wstring(iw) + L" x " + std::to_wstring(ih) + L" px   |   " + FormatSize(fsize);
        } else {
            delete bmp;
            return false;
        }
    } else if (ContainsExt(cfg.tips.text_ext, ext)) {
        TextPreviewResult res;
        if (!LoadTextPreviewFile(file_path, 16384, 24, res)) return false;
        text_body_ = res.text;
        meta_footer_ = std::wstring(EncodingName(res.encoding)) + L"   |   " + FormatSize(fsize);
        win_w = std::min(cfg.tips.preview_max_width, 520);
        win_h = std::min(cfg.tips.preview_max_height, 320);
    } else {
        return false;
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_DROPSHADOW;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kPreviewWindowClass;
    RegisterClassExW(&wc);

    POINT pt = ClampToMonitor(anchor, win_w, win_h);
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                            ipc::kPreviewWindowClass, title_.c_str(),
                            WS_POPUP | WS_VISIBLE,
                            pt.x, pt.y, win_w, win_h, nullptr, nullptr, hinst, this);
    if (!hwnd_) return false;

    UINT dpi = GetWindowDpiSafe(hwnd_);
    if (font_ui_) DeleteObject(font_ui_);
    if (font_mono_) DeleteObject(font_mono_);
    font_ui_   = CreateUiFont(9, dpi, true);
    font_mono_ = CreateUiFont(9, dpi, false, L"Consolas");
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void PreviewTooltipWnd::Paint(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::SolidBrush bg(ToGpColor(palette_.surface_card));
    g.FillRectangle(&bg, 0, 0, w, h);

    Gdiplus::Pen border(ToGpColor(palette_.tab_border), 1.0f);
    g.DrawRectangle(&border, 0, 0, w - 1, h - 1);

    // Header
    RECT hdr = {12, 8, w - 12, 30};
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, palette_.text_primary);
    HGDIOBJ oldF = SelectObject(hdc, font_ui_);
    DrawTextW(hdc, title_.c_str(), static_cast<int>(title_.size()), &hdr,
              DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    Gdiplus::Pen div(ToGpColor(palette_.divider), 1.0f);
    g.DrawLine(&div, 10.0f, 32.0f, static_cast<float>(w - 10), 32.0f);

    if (image_) {
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.DrawImage(image_, 12, 38, w - 24, h - 68);
    } else if (!text_body_.empty()) {
        SelectObject(hdc, font_mono_);
        SetTextColor(hdc, palette_.text_secondary);
        RECT body = {12, 38, w - 12, h - 28};
        DrawTextW(hdc, text_body_.c_str(), static_cast<int>(text_body_.size()),
                  &body, DT_LEFT | DT_TOP | DT_NOPREFIX | DT_EXPANDTABS);
    }

    // Footer metadata
    SelectObject(hdc, font_ui_);
    SetTextColor(hdc, palette_.text_muted);
    RECT ftr = {12, h - 24, w - 12, h - 6};
    DrawTextW(hdc, meta_footer_.c_str(), static_cast<int>(meta_footer_.size()),
              &ftr, DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(hdc, oldF);
}

LRESULT CALLBACK PreviewTooltipWnd::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    PreviewTooltipWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<PreviewTooltipWnd*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<PreviewTooltipWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self && msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        self->Paint(hdc, rc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (self && msg == WM_PRINTCLIENT) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        self->Paint(reinterpret_cast<HDC>(wp), rc);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ============================================================================
// SubDirTipWnd
// ============================================================================
SubDirTipWnd::SubDirTipWnd() = default;

SubDirTipWnd::~SubDirTipWnd() {
    Hide();
    if (font_) DeleteObject(font_);
}

void SubDirTipWnd::Hide() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

bool SubDirTipWnd::ShowForFolder(HINSTANCE hinst, const std::wstring& dir_path, POINT anchor,
                                 bool dark, std::function<void(const std::wstring&, bool)> on_pick) {
    Hide();
    EnsureGdiPlus();
    palette_      = MakePalette(dark);
    on_pick_      = std::move(on_pick);
    folder_title_ = TabBarModel::ExtractFolderName(dir_path);
    rows_.clear();

    auto items = EnumerateDirectory(dir_path, GetConfig().tips.subdir_tips_files, 16);
    for (auto& it : items) {
        rows_.push_back(Row{std::move(it.name), std::move(it.full_path), it.is_dir});
    }
    if (rows_.empty()) {
        rows_.push_back(Row{L"(Empty folder)", L"", false});
    }

    int row_h = 26;
    int win_w = 260;
    int win_h = 34 + static_cast<int>(rows_.size()) * row_h + 8;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_DROPSHADOW;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kSubDirWindowClass;
    RegisterClassExW(&wc);

    POINT pt = ClampToMonitor(anchor, win_w, win_h);
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                            ipc::kSubDirWindowClass, folder_title_.c_str(),
                            WS_POPUP | WS_VISIBLE,
                            pt.x, pt.y, win_w, win_h, nullptr, nullptr, hinst, this);
    if (!hwnd_) return false;
    if (font_) DeleteObject(font_);
    font_ = CreateUiFont(9, GetWindowDpiSafe(hwnd_), false);
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void SubDirTipWnd::Paint(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::SolidBrush bg(ToGpColor(palette_.surface_card));
    g.FillRectangle(&bg, 0, 0, w, h);
    Gdiplus::Pen border(ToGpColor(palette_.tab_border), 1.0f);
    g.DrawRectangle(&border, 0, 0, w - 1, h - 1);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldF = SelectObject(hdc, font_);
    SetTextColor(hdc, palette_.text_muted);
    RECT hdr = {10, 6, w - 10, 28};
    DrawTextW(hdc, folder_title_.c_str(), static_cast<int>(folder_title_.size()),
              &hdr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    Gdiplus::Pen div(ToGpColor(palette_.divider), 1.0f);
    g.DrawLine(&div, 8.0f, 30.0f, static_cast<float>(w - 8), 30.0f);

    int y = 34;
    for (size_t i = 0; i < rows_.size(); ++i) {
        if (static_cast<int>(i) == hover_row_) {
            Gdiplus::SolidBrush hbr(ToGpColor(palette_.button_hover));
            FillRoundedRect(g, 4.0f, static_cast<float>(y), static_cast<float>(w - 8), 24.0f, 4.0f, hbr);
        }
        if (rows_[i].is_dir) {
            DrawVectorIcon(g, VectorIcon::Folder, 10.0f, static_cast<float>(y + 5), 14.0f,
                           ToGpColor(palette_.text_secondary), ToGpColor(palette_.folder_amber));
        }
        SetTextColor(hdc, rows_[i].is_dir ? palette_.text_primary : palette_.text_secondary);
        RECT tr = {30, y, w - 10, y + 24};
        DrawTextW(hdc, rows_[i].name.c_str(), static_cast<int>(rows_[i].name.size()),
                  &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        y += 26;
    }
    SelectObject(hdc, oldF);
}

LRESULT CALLBACK SubDirTipWnd::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SubDirTipWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<SubDirTipWnd*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<SubDirTipWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            self->Paint(hdc, rc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int y = GET_Y_LPARAM(lp);
            int row = (y >= 34) ? ((y - 34) / 26) : -1;
            if (row >= static_cast<int>(self->rows_.size())) row = -1;
            if (row != self->hover_row_) {
                self->hover_row_ = row;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP:
        case WM_MBUTTONUP: {
            if (self->hover_row_ >= 0 && self->hover_row_ < static_cast<int>(self->rows_.size())) {
                std::wstring chosen = self->rows_[static_cast<size_t>(self->hover_row_)].full_path;
                bool new_tab = (msg == WM_MBUTTONUP);
                auto cb = self->on_pick_;
                self->Hide();
                if (cb && !chosen.empty()) cb(chosen, new_tab);
            }
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) self->Hide();
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ============================================================================
// TabSwitcherWnd (Ctrl+Tab Visual Overlay)
// ============================================================================
TabSwitcherWnd::TabSwitcherWnd() = default;

TabSwitcherWnd::~TabSwitcherWnd() {
    Cancel();
    if (font_) DeleteObject(font_);
    if (font_b_) DeleteObject(font_b_);
}

bool TabSwitcherWnd::Show(HINSTANCE hinst, HWND owner, const TabBarModel& model, bool dark,
                          std::function<void(size_t)> on_commit) {
    Cancel();
    if (model.Count() == 0) return false;
    EnsureGdiPlus();
    palette_   = MakePalette(dark);
    on_commit_ = std::move(on_commit);
    titles_.clear();
    paths_.clear();
    for (const auto& t : model.Tabs()) {
        titles_.push_back(t.EffectiveTitle());
        paths_.push_back(t.path);
    }
    selected_ = (model.ActiveIndex() + 1) % model.Count();

    int win_w = 480;
    int win_h = std::min(440, 48 + static_cast<int>(titles_.size()) * 36 + 16);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_DROPSHADOW;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kSwitcherWindowClass;
    RegisterClassExW(&wc);

    RECT orc{};
    if (owner && GetWindowRect(owner, &orc)) {
        int x = orc.left + ((orc.right - orc.left) - win_w) / 2;
        int y = orc.top + ((orc.bottom - orc.top) - win_h) / 2;
        hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                                ipc::kSwitcherWindowClass, L"Switch Tab",
                                WS_POPUP | WS_VISIBLE,
                                x, y, win_w, win_h, owner, nullptr, hinst, this);
    } else {
        int x = (GetSystemMetrics(SM_CXSCREEN) - win_w) / 2;
        int y = (GetSystemMetrics(SM_CYSCREEN) - win_h) / 2;
        hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                                ipc::kSwitcherWindowClass, L"Switch Tab",
                                WS_POPUP | WS_VISIBLE,
                                x, y, win_w, win_h, nullptr, nullptr, hinst, this);
    }
    if (!hwnd_) return false;
    UINT dpi = GetWindowDpiSafe(hwnd_);
    if (font_) DeleteObject(font_);
    if (font_b_) DeleteObject(font_b_);
    font_   = CreateUiFont(9, dpi, false);
    font_b_ = CreateUiFont(10, dpi, true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void TabSwitcherWnd::Cycle(int delta) {
    if (titles_.empty()) return;
    int n = static_cast<int>(titles_.size());
    selected_ = static_cast<size_t>((static_cast<int>(selected_) + delta + n) % n);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void TabSwitcherWnd::Commit() {
    auto cb = on_commit_;
    size_t idx = selected_;
    Cancel();
    if (cb) cb(idx);
}

void TabSwitcherWnd::Cancel() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void TabSwitcherWnd::Paint(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::SolidBrush bg(ToGpColor(palette_.surface_card));
    g.FillRectangle(&bg, 0, 0, w, h);
    Gdiplus::Pen border(ToGpColor(palette_.accent), 1.5f);
    g.DrawRectangle(&border, 0, 0, w - 1, h - 1);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldF = SelectObject(hdc, font_b_);
    SetTextColor(hdc, palette_.text_primary);
    RECT hdr = {14, 10, w - 14, 34};
    DrawTextW(hdc, L"Switch Tab (Ctrl+Tab)", -1, &hdr, DT_SINGLELINE | DT_VCENTER);

    int y = 44;
    for (size_t i = 0; i < titles_.size(); ++i) {
        bool sel = (i == selected_);
        if (sel) {
            Gdiplus::SolidBrush sbr(ToGpColor(palette_.accent, 45));
            FillRoundedRect(g, 8.0f, static_cast<float>(y), static_cast<float>(w - 16), 32.0f, 5.0f, sbr);
        }
        DrawVectorIcon(g, VectorIcon::Folder, 16.0f, static_cast<float>(y + 9), 14.0f,
                       ToGpColor(palette_.text_secondary), ToGpColor(palette_.folder_amber));
        SelectObject(hdc, sel ? font_b_ : font_);
        SetTextColor(hdc, palette_.text_primary);
        RECT tr = {38, y + 2, w - 16, y + 18};
        DrawTextW(hdc, titles_[i].c_str(), static_cast<int>(titles_[i].size()),
                  &tr, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, font_);
        SetTextColor(hdc, palette_.text_muted);
        RECT pr = {38, y + 17, w - 16, y + 31};
        DrawTextW(hdc, paths_[i].c_str(), static_cast<int>(paths_[i].size()),
                  &pr, DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
        y += 36;
    }
    SelectObject(hdc, oldF);
}

LRESULT CALLBACK TabSwitcherWnd::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    TabSwitcherWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<TabSwitcherWnd*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<TabSwitcherWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        self->Paint(hdc, rc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_KEYDOWN) {
        if (wp == VK_TAB || wp == VK_DOWN) {
            self->Cycle((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
            return 0;
        }
        if (wp == VK_UP) { self->Cycle(-1); return 0; }
        if (wp == VK_RETURN) { self->Commit(); return 0; }
        if (wp == VK_ESCAPE) { self->Cancel(); return 0; }
    }
    if (msg == WM_LBUTTONUP) {
        int y = GET_Y_LPARAM(lp);
        if (y >= 44) {
            size_t idx = static_cast<size_t>((y - 44) / 36);
            if (idx < self->titles_.size()) {
                self->selected_ = idx;
                self->Commit();
            }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace qt::ui
