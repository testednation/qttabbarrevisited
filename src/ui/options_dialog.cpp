// QTTabBar Native 14-Category Win32 Options Dialog Implementation

#include "options_dialog.h"
#include "qt/qt_version.h"
#include "qt/qt_groups.h"
#include "qt/qt_apps.h"
#include "qt/qt_i18n.h"
#include "../shell/instance_manager.h"
#include "../shell/plugin_host.h"
#include <windowsx.h>
#include <cstdlib>

namespace qt::ui {

namespace {
enum : UINT {
    kIdOptOk     = 43001,
    kIdOptCancel = 43002,
    kIdOptApply  = 43003,
    kIdOptBase   = 43100,
};

const wchar_t* kCategories[14] = {
    L"Window", L"Tabs", L"Tweaks", L"Tooltips", L"General",
    L"Appearance", L"Mouse", L"Keyboard", L"Groups", L"Apps",
    L"Button Bar", L"Plugins", L"Language", L"About"
};

constexpr int kSidebarW = 164;
constexpr int kCatItemH = 30;
} // namespace

OptionsDialogWnd::OptionsDialogWnd() = default;

OptionsDialogWnd::~OptionsDialogWnd() {
    if (hwnd_) DestroyWindow(hwnd_);
    if (font_) DeleteObject(font_);
    if (font_bold_) DeleteObject(font_bold_);
    if (font_title_) DeleteObject(font_title_);
    if (bg_brush_) DeleteObject(bg_brush_);
    if (card_brush_) DeleteObject(card_brush_);
}

bool OptionsDialogWnd::Show(HINSTANCE hinst, HWND owner, bool dark,
                            std::function<void()> on_applied) {
    if (hwnd_ && IsWindow(hwnd_)) {
        SetForegroundWindow(hwnd_);
        return true;
    }
    EnsureGdiPlus();
    hinst_      = hinst;
    palette_    = MakePalette(dark);
    working_    = GetConfig();
    on_applied_ = std::move(on_applied);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kOptionsWindowClass;
    RegisterClassExW(&wc);

    int w = 780, h = 540;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    hwnd_ = CreateWindowExW(0, ipc::kOptionsWindowClass,
                            L"QTTabBar Options (Native C++)",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN,
                            x, y, w, h, owner, nullptr, hinst, this);
    if (!hwnd_) return false;

    dpi_        = GetWindowDpiSafe(hwnd_);
    font_       = CreateUiFont(9, dpi_, false);
    font_bold_  = CreateUiFont(9, dpi_, true);
    font_title_ = CreateUiFont(13, dpi_, true);
    bg_brush_   = CreateSolidBrush(palette_.rebar_bg);
    card_brush_ = CreateSolidBrush(palette_.surface_card);

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    int cw = rc.right - rc.left;
    int ch = rc.bottom - rc.top;

    auto mkBtn = [&](const wchar_t* txt, UINT id, int bx) {
        HWND b = CreateWindowExW(0, L"BUTTON", txt, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 bx, ch - 42, 86, 28, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), hinst_, nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return b;
    };
    btn_ok_     = mkBtn(L"OK",     kIdOptOk,     cw - 284);
    btn_cancel_ = mkBtn(L"Cancel", kIdOptCancel, cw - 190);
    btn_apply_  = mkBtn(L"Apply",  kIdOptApply,  cw - 96);

    BuildCategoryControls(selected_cat_);
    return true;
}

void OptionsDialogWnd::ClearCategoryControls() {
    for (HWND h : page_controls_) {
        if (h) DestroyWindow(h);
    }
    page_controls_.clear();
    bound_bools_.clear();
    bound_ints_.clear();
}

void OptionsDialogWnd::BuildCategoryControls(int cat_index) {
    // Capture current page edits before switching
    for (const auto& b : bound_bools_) {
        if (b.hwnd && b.ptr) *b.ptr = (SendMessageW(b.hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
    for (const auto& iv : bound_ints_) {
        if (iv.hwnd && iv.ptr) {
            wchar_t buf[64] = {};
            GetWindowTextW(iv.hwnd, buf, 64);
            *iv.ptr = static_cast<int32_t>(_wtoi(buf));
        }
    }

    ClearCategoryControls();
    selected_cat_ = cat_index;

    int x = kSidebarW + 24;
    int y = 58;
    int id = kIdOptBase;

    auto addCheck = [&](const wchar_t* label, bool* ptr) {
        HWND h = CreateWindowExW(0, L"BUTTON", label,
                                 WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                 x, y, 540, 24, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id++)), hinst_, nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        if (ptr && *ptr) SendMessageW(h, BM_SETCHECK, BST_CHECKED, 0);
        page_controls_.push_back(h);
        if (ptr) bound_bools_.push_back({h, ptr});
        y += 28;
    };

    auto addInt = [&](const wchar_t* label, int32_t* ptr) {
        HWND lbl = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE,
                                   x, y + 3, 280, 20, hwnd_, nullptr, hinst_, nullptr);
        SendMessageW(lbl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        page_controls_.push_back(lbl);

        std::wstring val = ptr ? std::to_wstring(*ptr) : L"0";
        HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", val.c_str(),
                                  WS_CHILD | WS_VISIBLE | ES_NUMBER,
                                  x + 290, y, 90, 22, hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id++)), hinst_, nullptr);
        SendMessageW(ed, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        page_controls_.push_back(ed);
        if (ptr) bound_ints_.push_back({ed, ptr});
        y += 30;
    };

    auto addLabel = [&](const std::wstring& text, int height = 22) {
        HWND lbl = CreateWindowExW(0, L"STATIC", text.c_str(), WS_CHILD | WS_VISIBLE,
                                   x, y, 540, height, hwnd_, nullptr, hinst_, nullptr);
        SendMessageW(lbl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        page_controls_.push_back(lbl);
        y += height + 6;
    };

    switch (cat_index) {
        case 0: // Window
            addCheck(L"Capture new Explorer windows as tabs", &working_.window.capture_new_windows);
            addCheck(L"Restore open tabs on Explorer startup", &working_.window.restore_session);
            addCheck(L"Restore only locked tabs", &working_.window.restore_only_locked);
            addCheck(L"Enable QTTabBar on every Explorer window (Windows 11 auto-attach)", &working_.window.auto_enable_experimental);
            addCheck(L"Close button closes unlocked tabs only", &working_.window.close_btn_closes_unlocked);
            addCheck(L"Close button closes single tab instead of window", &working_.window.close_btn_closes_single_tab);
            addCheck(L"Send Explorer window to tray on Close", &working_.window.tray_on_close);
            addCheck(L"Send Explorer window to tray on Minimize", &working_.window.tray_on_minimize);
            addCheck(L"Open new Explorer windows maximized", &working_.window.open_explorer_maximized);
            break;

        case 1: // Tabs
            addCheck(L"Activate newly opened tabs immediately", &working_.tabs.activate_new_tab);
            addCheck(L"Reuse existing tab if folder is already open", &working_.tabs.never_open_same);
            addCheck(L"Disambiguate tabs with identical folder names", &working_.tabs.rename_ambiguous_tabs);
            addCheck(L"Show folder icons on tabs", &working_.tabs.show_folder_icon);
            addCheck(L"Show drive letters on tab titles", &working_.tabs.show_drive_letters);
            addCheck(L"Show close (x) buttons on tabs", &working_.tabs.show_close_buttons);
            addCheck(L"Show close buttons only on hover", &working_.tabs.close_btns_on_hover);
            addCheck(L"Require Alt key to show close buttons", &working_.tabs.close_btns_with_alt);
            addCheck(L"Allow multiple tab rows", &working_.tabs.multiple_tab_rows);
            addCheck(L"Show '+' New Tab button on tab strip", &working_.tabs.need_plus_button);
            break;

        case 2: // Tweaks
            addCheck(L"Always show column headers in all view modes", &working_.tweaks.always_show_headers);
            addCheck(L"Exclude file extension when renaming with F2", &working_.tweaks.kill_ext_while_renaming);
            addCheck(L"Backspace navigates up one folder level", &working_.tweaks.backspace_up_level);
            addCheck(L"Shift + Mouse Wheel scrolls horizontally", &working_.tweaks.horizontal_scroll);
            addCheck(L"Wrap arrow-key selection at top/bottom", &working_.tweaks.wrap_arrow_key_selection);
            addCheck(L"Show grid lines in Details view", &working_.tweaks.details_grid_lines);
            addCheck(L"Enable alternating row colors in Details view", &working_.tweaks.alternate_row_colors);
            break;

        case 3: // Tooltips
            addCheck(L"Enable Subfolder Tip menus on folder hover", &working_.tips.show_subdir_tips);
            addCheck(L"Show files inside Subfolder Tip menus", &working_.tips.subdir_tips_files);
            addCheck(L"Show hover file previews inside Subfolder Tip menus", &working_.tips.subdir_tips_preview);
            addCheck(L"Only show Subfolder Tip while Shift is held", &working_.tips.subdir_tips_with_shift);
            addCheck(L"Enable hover image & text file previews", &working_.tips.show_tooltip_previews);
            addCheck(L"Only show hover previews while Shift is held", &working_.tips.show_previews_with_shift);
            addCheck(L"Show file metadata footer (size / dimensions / encoding)", &working_.tips.show_preview_info);
            addInt(L"Preview maximum width (px):", &working_.tips.preview_max_width);
            addInt(L"Preview maximum height (px):", &working_.tips.preview_max_height);
            break;

        case 4: // General
            addCheck(L"Keep recently closed tabs history", &working_.misc.keep_history);
            addInt(L"Maximum closed tab history entries:", &working_.misc.tab_history_count);
            addCheck(L"Keep recently opened files history", &working_.misc.keep_recent_files);
            addInt(L"Maximum recent file history entries:", &working_.misc.file_history_count);
            addInt(L"Network path timeout (seconds, 0 = default):", &working_.misc.network_timeout);
            addCheck(L"Enable diagnostic file logging (%APPDATA%\\QTTabBar)", &working_.misc.enable_log);
            break;

        case 5: // Appearance
            addInt(L"Tab height (px):", &working_.skin.tab_height);
            addInt(L"Tab minimum width (px):", &working_.skin.tab_min_width);
            addInt(L"Tab maximum width (px):", &working_.skin.tab_max_width);
            addCheck(L"Fixed-width tabs", &working_.skin.fixed_width_tabs);
            addCheck(L"Bold text on active tab", &working_.skin.active_tab_in_bold);
            addCheck(L"Center tab titles", &working_.skin.tab_text_centered);
            addCheck(L"Use custom rebar background color", &working_.skin.use_rebar_bg_color);
            addCheck(L"Disable automatic Dark/Light theme switching", &working_.skin.auto_color_change_close);
            break;

        case 6: // Mouse
            addCheck(L"Mouse wheel scrolls inactive window under cursor", &working_.mouse.mouse_scrolls_hot_wnd);
            addLabel(L"Default Mouse Bindings (persisted MouseChord / BindAction contracts):", 22);
            addLabel(L"  • Tab Middle-Click: Close Tab    |   Tab Ctrl+Click: Lock Tab", 20);
            addLabel(L"  • Tab Double-Click: Up One Level |   Bar Double-Click: New Tab", 20);
            addLabel(L"  • Explorer Blank Double-Click: Up One Level", 20);
            addLabel(L"  • Explorer Blank Ctrl+Double-Click: Open Terminal Here", 20);
            addLabel(L"  • Folder Middle-Click: Open in New Tab (Ctrl: Background)", 20);
            break;

        case 7: // Keyboard
            addCheck(L"Show visual Ctrl+Tab switcher overlay", &working_.keys.use_tab_switcher);
            addLabel(L"Default Keyboard Shortcuts:", 22);
            addLabel(L"  • Ctrl+T: New Tab   |  Ctrl+W: Close Tab  |  Ctrl+Shift+Z: Restore Tab", 20);
            addLabel(L"  • Ctrl+Tab / Ctrl+Shift+Tab: Next / Previous Tab", 20);
            addLabel(L"  • Alt+Left / Alt+Right: Back / Forward   |  Alt+O: Options", 20);
            addLabel(L"  • Ctrl+D: Create Group   |  Ctrl+O: Browse Folder", 20);
            break;

        case 8: { // Groups
            addLabel(L"Configured Tab Groups (HKCU\\Software\\QTTabBar\\Groups):", 22);
            const auto& grps = GroupsManager::Instance().Groups();
            if (grps.empty()) {
                addLabel(L"  (No groups saved yet — right-click a tab or use Groups button to create one)", 22);
            } else {
                for (const auto& g : grps) {
                    addLabel(L"  • " + g.name + L" (" + std::to_wstring(g.paths.size()) + L" folders)" +
                             (g.startup ? L" [Startup]" : L""), 20);
                }
            }
            break;
        }

        case 9: { // Apps
            addLabel(L"Configured User Applications (supports %cd%, %c%, %d%, %f%, %s%):", 22);
            const auto& apps = AppsManager::Instance().Apps();
            if (apps.empty()) {
                addLabel(L"  (No user apps configured yet)", 22);
            } else {
                for (const auto& a : apps) {
                    addLabel(L"  • " + a.name + L" -> " + a.path + L" " + a.args, 20);
                }
            }
            break;
        }

        case 10: // Button Bar
            addCheck(L"Use large toolbar buttons (34px)", &working_.bbar.large_buttons);
            addCheck(L"Show text labels next to dropdown buttons", &working_.bbar.show_button_labels);
            addCheck(L"Lock Filter Box width", &working_.bbar.lock_search_bar_width);
            addCheck(L"Lock dropdown menu item order", &working_.bbar.lock_dropdown_buttons);
            break;

        case 11: { // Plugins
            addLabel(L"Native C ABI Plugins (v" + std::to_wstring(QTTABBAR_PLUGIN_API_VERSION) + L" — zero .NET):", 22);
            const auto& plugs = PluginHost::Instance().Plugins();
            if (plugs.empty()) {
                addLabel(L"  Place native *.dll plugins in the Plugins\\ folder beside QTTabBar.dll.", 22);
            } else {
                for (const auto& p : plugs) {
                    addLabel(L"  • " + p.name + L" v" + p.version + L" — " + p.description, 20);
                }
            }
            break;
        }

        case 12: // Language
            addCheck(L"Use external XML language pack (Translations\\Lng_QTTabBar_*.xml)", &working_.lang.use_lang_file);
            addLabel(L"Active Language: " + Localization::Instance().LanguageName(), 22);
            addLabel(L"Bundled XML packs: English, Chinese, German, Spanish, French, Portuguese, Russian, Turkish", 36);
            break;

        case 13: // About
            addLabel(std::wstring(QTTABBAR_PRODUCT_NAME) + L" v" + QTTABBAR_VERSION_WSTR, 24);
            addLabel(L"100% Native C/C++20 Win32 + COM + GDI+ Reimplementation — Zero .NET Framework", 24);
            addLabel(L"  • Single zero-dependency QTTabBar.dll (x64 & x86) with built-in MinHook engine", 20);
            addLabel(L"  • Pure C++ MD5/SHA-1/SHA-256/SHA-512 hasher & multi-encoding text previewer", 20);
            addLabel(L"  • Full registry & enum contract compatibility with classic QTTabBar settings", 20);
            addLabel(L"  • Licensed under GNU General Public License v3.0", 20);
            break;
    }

    InvalidateRect(hwnd_, nullptr, TRUE);
}

void OptionsDialogWnd::ApplyChanges() {
    for (const auto& b : bound_bools_) {
        if (b.hwnd && b.ptr) *b.ptr = (SendMessageW(b.hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
    for (const auto& iv : bound_ints_) {
        if (iv.hwnd && iv.ptr) {
            wchar_t buf[64] = {};
            GetWindowTextW(iv.hwnd, buf, 64);
            *iv.ptr = static_cast<int32_t>(_wtoi(buf));
        }
    }
    working_.Validate();
    SetConfig(working_);
    SaveConfigToRegistry(GetConfig());
    InstanceManager::Instance().BroadcastConfigChanged();
    if (on_applied_) on_applied_();
}

void OptionsDialogWnd::PaintChrome(HDC hdc, const RECT& rc) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    // Main content background
    Gdiplus::SolidBrush mainBg(ToGpColor(palette_.surface_card));
    g.FillRectangle(&mainBg, kSidebarW, 0, w - kSidebarW, h);

    // Sidebar background
    Gdiplus::SolidBrush sideBg(ToGpColor(palette_.surface_sidebar));
    g.FillRectangle(&sideBg, 0, 0, kSidebarW, h);

    // Bottom footer bar
    Gdiplus::SolidBrush footBg(ToGpColor(palette_.rebar_bg));
    g.FillRectangle(&footBg, kSidebarW, h - 54, w - kSidebarW, 54);

    // Dividers
    Gdiplus::Pen div(ToGpColor(palette_.divider), 1.0f);
    g.DrawLine(&div, static_cast<float>(kSidebarW), 0.0f, static_cast<float>(kSidebarW), static_cast<float>(h));
    g.DrawLine(&div, static_cast<float>(kSidebarW), static_cast<float>(h - 54),
               static_cast<float>(w), static_cast<float>(h - 54));

    // Sidebar categories
    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < 14; ++i) {
        int y = 12 + i * kCatItemH;
        bool sel = (i == selected_cat_);
        bool hov = (i == hover_cat_);
        if (sel || hov) {
            Gdiplus::SolidBrush hl(ToGpColor(sel ? palette_.tab_active_bg : palette_.button_hover));
            FillRoundedRect(g, 8.0f, static_cast<float>(y), static_cast<float>(kSidebarW - 16),
                            static_cast<float>(kCatItemH - 2), 5.0f, hl);
        }
        if (sel) {
            Gdiplus::SolidBrush acc(ToGpColor(palette_.accent));
            FillRoundedRect(g, 8.0f, static_cast<float>(y + 5), 3.0f,
                            static_cast<float>(kCatItemH - 12), 1.5f, acc);
        }
        HGDIOBJ oldF = SelectObject(hdc, sel ? font_bold_ : font_);
        SetTextColor(hdc, sel ? palette_.text_primary : palette_.text_secondary);
        RECT tr = {20, y, kSidebarW - 12, y + kCatItemH - 2};
        DrawTextW(hdc, kCategories[i], -1, &tr, DT_SINGLELINE | DT_VCENTER);
        SelectObject(hdc, oldF);
    }

    // Active category header title
    HGDIOBJ oldF = SelectObject(hdc, font_title_);
    SetTextColor(hdc, palette_.text_primary);
    RECT hdr = {kSidebarW + 24, 14, w - 20, 44};
    DrawTextW(hdc, kCategories[selected_cat_], -1, &hdr, DT_SINGLELINE | DT_VCENTER);
    SelectObject(hdc, oldF);
    g.DrawLine(&div, static_cast<float>(kSidebarW + 24), 46.0f, static_cast<float>(w - 24), 46.0f);
}

LRESULT CALLBACK OptionsDialogWnd::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    OptionsDialogWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<OptionsDialogWnd*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<OptionsDialogWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT OptionsDialogWnd::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            PaintChrome(hdc, rc);
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_PRINTCLIENT: {
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            PaintChrome(reinterpret_cast<HDC>(wp), rc);
            return 0;
        }

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, palette_.text_primary);
            SetBkColor(hdc, palette_.surface_card);
            return reinterpret_cast<LRESULT>(card_brush_);
        }

        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            int hit = (x < kSidebarW && y >= 12) ? ((y - 12) / kCatItemH) : -1;
            if (hit < 0 || hit >= 14) hit = -1;
            if (hit != hover_cat_) {
                hover_cat_ = hit;
                RECT side{0, 0, kSidebarW, 540};
                InvalidateRect(hwnd_, &side, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lp);
            int y = GET_Y_LPARAM(lp);
            if (x < kSidebarW && y >= 12) {
                int hit = (y - 12) / kCatItemH;
                if (hit >= 0 && hit < 14 && hit != selected_cat_) {
                    BuildCategoryControls(hit);
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wp);
            if (id == kIdOptApply) { ApplyChanges(); return 0; }
            if (id == kIdOptOk)    { ApplyChanges(); DestroyWindow(hwnd_); return 0; }
            if (id == kIdOptCancel){ DestroyWindow(hwnd_); return 0; }
            break;
        }

        case WM_DESTROY:
            ClearCategoryControls();
            hwnd_ = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace qt::ui
