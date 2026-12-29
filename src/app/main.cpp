// QTTabBar Native Manager, Registration CLI & Live Explorer Workbench (QTTabBarManager.exe)

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "qt/qt_version.h"
#include "qt/qt_config.h"
#include "qt/qt_tab_model.h"
#include "qt/qt_groups.h"
#include "qt/qt_apps.h"
#include "qt/qt_hash.h"
#include "qt/qt_encoding.h"
#include "qt/qt_i18n.h"
#include "qt/qt_log.h"
#include "../shell/shell_browser.h"
#include "../shell/plugin_host.h"
#include "../ui/theme.h"
#include "../ui/tab_strip.h"
#include "../ui/button_bar.h"
#include "../ui/popups.h"
#include "../ui/hash_dialog.h"
#include "../ui/options_dialog.h"

namespace {

using namespace qt;
using namespace qt::ui;

struct WorkbenchApp {
    HWND                hwnd = nullptr;
    HINSTANCE           hinst = nullptr;
    bool                dark_mode = true;
    UiPalette           pal = MakePalette(true);
    UINT                dpi = 96;
    HFONT               font = nullptr;
    HFONT               font_bold = nullptr;
    HFONT               font_mono = nullptr;
    HFONT               font_small = nullptr;

    TabBarModel         model;
    TabStripControl     tab_strip;
    ButtonBarControl    button_bar;
    OptionsDialogWnd    options_dlg;
    HashDialogWnd       hash_dlg;
    TabSwitcherWnd      switcher;
    SubDirTipWnd        sdt;
    PreviewTooltipWnd   preview;

    std::wstring        status_text;
    std::wstring        active_filter;
    std::wstring        shot_path;
    bool                topmost = false;

    struct DemoItem {
        std::wstring name;
        std::wstring type;
        std::wstring size_str;
        std::wstring modified;
        bool         is_dir;
    };
    std::vector<DemoItem> demo_items;

    void SeedDemoWorkspace() {
        model.OpenTab(L"C:\\Users\\Dev\\Projects\\qttabbarrevisited", TabPos::Rightmost, true, false, true);
        model.OpenTab(L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\core", TabPos::Rightmost, false, false, false);
        model.OpenTab(L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\shell", TabPos::Rightmost, false, false, false);
        model.OpenTab(L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\ui", TabPos::Rightmost, false, false, false);
        model.OpenTab(L"D:\\Downloads\\Releases", TabPos::Rightmost, false, false, false);
        model.OpenTab(L"C:\\Windows\\System32", TabPos::Rightmost, false, false, true);
        model.UpdateAmbiguousTitles(true, false);

        GroupsManager::Instance().AddGroup(L"Workspace", {
            L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\core",
            L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\shell",
            L"C:\\Users\\Dev\\Projects\\qttabbarrevisited\\src\\ui"
        }, 0, true);
        GroupsManager::Instance().AddGroup(L"Media & Assets", {
            L"D:\\Downloads\\Releases",
            L"D:\\Pictures\\Screenshots"
        }, 0, false);

        AppsManager::Instance().AddApp(UserApp{L"Windows Terminal", L"wt.exe", L"-d %cd%", L"%cd%", 0, -1});
        AppsManager::Instance().AddApp(UserApp{L"VS Code", L"code.exe", L"%cd%", L"%cd%", 0, -1});

        demo_items = {
            {L"include",           L"File folder",     L"",          L"2026-12-29 13:05", true},
            {L"MinHook",           L"File folder",     L"",          L"2026-12-29 13:06", true},
            {L"plugins",           L"File folder",     L"",          L"2026-12-29 13:18", true},
            {L"src",               L"File folder",     L"",          L"2026-12-29 13:20", true},
            {L"tests",             L"File folder",     L"",          L"2026-12-29 13:21", true},
            {L"Translations",      L"File folder",     L"",          L"2026-12-29 13:06", true},
            {L"CMakeLists.txt",    L"CMake Script",    L"4.8 KB",    L"2026-12-29 13:22", false},
            {L"QTTabBar.dll",      L"Native COM DLL",  L"482 KB",    L"2026-12-29 13:24", false},
            {L"QTTabBarManager.exe",L"Application",    L"416 KB",    L"2026-12-29 13:24", false},
            {L"README.md",         L"Markdown File",   L"6.4 KB",    L"2026-12-29 13:25", false},
            {L"SHA256SUMS.txt",    L"Text Document",   L"0.6 KB",    L"2026-12-29 13:25", false},
        };
        status_text = L"6 tabs open  |  Zero .NET dependencies  |  Native C++20 Win32 + COM + GDI+  |  v" QTTABBAR_VERSION_WSTR;
    }

    std::wstring CurrentClockString() const {
        std::time_t now = std::time(nullptr);
        std::tm tmv{};
        localtime_s(&tmv, &now);
        wchar_t buf[32];
        swprintf(buf, 32, L"%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
        return buf;
    }

    void ApplyTheme(bool dark) {
        dark_mode = dark;
        pal = MakePalette(dark);
        tab_strip.SetDarkMode(dark);
        button_bar.SetDarkMode(dark);
        if (hwnd) InvalidateRect(hwnd, nullptr, FALSE);
    }

    void Layout(int w, int h) {
        int bbar_h = button_bar.DesiredHeight();
        int tabs_h = tab_strip.DesiredHeight(w);
        if (button_bar.Hwnd()) SetWindowPos(button_bar.Hwnd(), nullptr, 0, 0, w, bbar_h, SWP_NOZORDER);
        if (tab_strip.Hwnd())  SetWindowPos(tab_strip.Hwnd(), nullptr, 0, bbar_h, w, tabs_h, SWP_NOZORDER);
        (void)h;
    }

    void PaintExplorerBody(HDC hdc, const RECT& rc) {
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        int top_y = button_bar.DesiredHeight() + tab_strip.DesiredHeight(w);
        int status_h = ScaleDpi(28, dpi);
        int body_h = h - top_y - status_h;
        if (body_h <= 0) return;

        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ oldBmp = SelectObject(memDC, bmp);

        {
            Gdiplus::Graphics g(memDC);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

            // Base background
            Gdiplus::SolidBrush bg(ToGpColor(pal.surface_card));
            g.FillRectangle(&bg, 0, 0, w, h);

            // Address / Breadcrumb Bar
            int addr_h = ScaleDpi(36, dpi);
            Gdiplus::SolidBrush addrBg(ToGpColor(pal.rebar_bg));
            g.FillRectangle(&addrBg, 0, top_y, w, addr_h);
            Gdiplus::Pen divPen(ToGpColor(pal.divider), 1.0f);
            g.DrawLine(&divPen, 0.0f, static_cast<float>(top_y + addr_h - 1),
                       static_cast<float>(w), static_cast<float>(top_y + addr_h - 1));

            // Breadcrumb pill box
            int pill_x = ScaleDpi(12, dpi);
            int pill_y = top_y + ScaleDpi(5, dpi);
            int pill_w = w - ScaleDpi(230, dpi);
            int pill_h = addr_h - ScaleDpi(10, dpi);
            Gdiplus::SolidBrush inpBg(ToGpColor(pal.surface_input));
            FillRoundedRect(g, static_cast<float>(pill_x), static_cast<float>(pill_y),
                            static_cast<float>(pill_w), static_cast<float>(pill_h), 5.0f, inpBg);
            Gdiplus::Pen inpBorder(ToGpColor(pal.tab_border), 1.0f);
            StrokeRoundedRect(g, static_cast<float>(pill_x), static_cast<float>(pill_y),
                              static_cast<float>(pill_w), static_cast<float>(pill_h), 5.0f, inpBorder);

            DrawVectorIcon(g, VectorIcon::Folder, static_cast<float>(pill_x + 8),
                           static_cast<float>(pill_y + 6), 14.0f,
                           ToGpColor(pal.text_secondary), ToGpColor(pal.folder_amber));

            SetBkMode(memDC, TRANSPARENT);
            HGDIOBJ oldF = SelectObject(memDC, font);
            SetTextColor(memDC, pal.text_primary);
            std::wstring cur_path = model.ActiveTab() ? model.ActiveTab()->path : L"C:\\";
            RECT path_rc = {pill_x + 28, pill_y, pill_x + pill_w - 8, pill_y + pill_h};
            DrawTextW(memDC, cur_path.c_str(), static_cast<int>(cur_path.size()),
                      &path_rc, DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS | DT_NOPREFIX);

            // Architecture badge on right of address bar
            int badge_x = w - ScaleDpi(208, dpi);
            Gdiplus::SolidBrush badgeBg(ToGpColor(pal.accent, 36));
            FillRoundedRect(g, static_cast<float>(badge_x), static_cast<float>(pill_y),
                            static_cast<float>(ScaleDpi(196, dpi)), static_cast<float>(pill_h), 5.0f, badgeBg);
            SelectObject(memDC, font_bold);
            SetTextColor(memDC, pal.accent);
            RECT badge_rc = {badge_x, pill_y, badge_x + ScaleDpi(196, dpi), pill_y + pill_h};
            DrawTextW(memDC, L"Native C++20  |  Zero .NET", -1, &badge_rc, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

            // Split body: Left Navigation Pane | Center File List | Right Live Preview & SubDirTip Showcase
            int content_y = top_y + addr_h;
            int content_h = h - content_y - status_h;
            int nav_w     = ScaleDpi(200, dpi);
            int right_w   = ScaleDpi(390, dpi);
            int list_x    = nav_w;
            int list_w    = std::max(260, w - nav_w - right_w);

            // Left Navigation Sidebar
            Gdiplus::SolidBrush navBg(ToGpColor(pal.surface_sidebar));
            g.FillRectangle(&navBg, 0, content_y, nav_w, content_h);
            g.DrawLine(&divPen, static_cast<float>(nav_w), static_cast<float>(content_y),
                       static_cast<float>(nav_w), static_cast<float>(content_y + content_h));

            const wchar_t* nav_sections[] = {
                L"Quick Access", L"  Desktop", L"  Downloads", L"  Documents", L"  qttabbarrevisited",
                L"Tab Groups", L"  Workspace (3 tabs)", L"  Media & Assets (2 tabs)",
                L"This PC", L"  Local Disk (C:)", L"  Data Drive (D:)"
            };
            int ny = content_y + ScaleDpi(12, dpi);
            for (int i = 0; i < 11; ++i) {
                bool is_hdr = (nav_sections[i][0] != L' ');
                bool is_sel = (i == 4);
                if (is_sel) {
                    Gdiplus::SolidBrush sbg(ToGpColor(pal.accent, 40));
                    FillRoundedRect(g, 8.0f, static_cast<float>(ny), static_cast<float>(nav_w - 16), 26.0f, 5.0f, sbg);
                }
                if (!is_hdr) {
                    DrawVectorIcon(g, (i == 6 || i == 7) ? VectorIcon::Groups : VectorIcon::Folder,
                                   16.0f, static_cast<float>(ny + 6), 13.0f,
                                   ToGpColor(pal.text_secondary), ToGpColor(i == 6 || i == 7 ? pal.accent : pal.folder_amber));
                }
                SelectObject(memDC, is_hdr || is_sel ? font_bold : font);
                SetTextColor(memDC, is_hdr ? pal.text_muted : (is_sel ? pal.text_primary : pal.text_secondary));
                RECT nr = {is_hdr ? 14 : 34, ny, nav_w - 10, ny + 26};
                DrawTextW(memDC, is_hdr ? nav_sections[i] : (nav_sections[i] + 2), -1,
                          &nr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                ny += is_hdr ? 26 : 28;
            }

            // Center Explorer Details View
            int hdr_h = ScaleDpi(28, dpi);
            Gdiplus::SolidBrush colHdrBg(ToGpColor(pal.rebar_bg));
            g.FillRectangle(&colHdrBg, list_x, content_y, list_w, hdr_h);
            g.DrawLine(&divPen, static_cast<float>(list_x), static_cast<float>(content_y + hdr_h),
                       static_cast<float>(list_x + list_w), static_cast<float>(content_y + hdr_h));

            SelectObject(memDC, font_bold);
            SetTextColor(memDC, pal.text_secondary);
            RECT c1 = {list_x + 36, content_y, list_x + 250, content_y + hdr_h};
            RECT c2 = {list_x + 255, content_y, list_x + 390, content_y + hdr_h};
            RECT c3 = {list_x + 395, content_y, list_x + 480, content_y + hdr_h};
            RECT c4 = {list_x + 485, content_y, list_x + list_w - 10, content_y + hdr_h};
            DrawTextW(memDC, L"Name", -1, &c1, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            DrawTextW(memDC, L"Type", -1, &c2, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            DrawTextW(memDC, L"Size", -1, &c3, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
            DrawTextW(memDC, L"Date modified", -1, &c4, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

            int ry = content_y + hdr_h + 4;
            int row_h = ScaleDpi(28, dpi);
            for (size_t i = 0; i < demo_items.size(); ++i) {
                if (ry + row_h > content_y + content_h) break;
                const auto& it = demo_items[i];
                bool selected = (i == 6); // Highlight CMakeLists.txt (previewed on right)
                if (selected) {
                    Gdiplus::SolidBrush selBr(ToGpColor(pal.accent, 42));
                    FillRoundedRect(g, static_cast<float>(list_x + 6), static_cast<float>(ry),
                                    static_cast<float>(list_w - 12), static_cast<float>(row_h - 2), 4.0f, selBr);
                } else if (i % 2 == 1) {
                    Gdiplus::SolidBrush altBr(ToGpColor(pal.dark ? RGB(41, 41, 46) : RGB(249, 250, 252)));
                    g.FillRectangle(&altBr, list_x + 6, ry, list_w - 12, row_h - 2);
                }
                if (it.is_dir) {
                    DrawVectorIcon(g, VectorIcon::Folder, static_cast<float>(list_x + 14),
                                   static_cast<float>(ry + 6), 14.0f,
                                   ToGpColor(pal.text_secondary), ToGpColor(pal.folder_amber));
                } else {
                    DrawVectorIcon(g, VectorIcon::Copy, static_cast<float>(list_x + 14),
                                   static_cast<float>(ry + 6), 14.0f,
                                   ToGpColor(pal.accent), ToGpColor(pal.accent));
                }
                SelectObject(memDC, selected ? font_bold : font);
                SetTextColor(memDC, pal.text_primary);
                RECT r1 = {list_x + 36, ry, list_x + 250, ry + row_h - 2};
                DrawTextW(memDC, it.name.c_str(), -1, &r1, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                SelectObject(memDC, font);
                SetTextColor(memDC, pal.text_secondary);
                RECT r2 = {list_x + 255, ry, list_x + 390, ry + row_h - 2};
                DrawTextW(memDC, it.type.c_str(), -1, &r2, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                RECT r3 = {list_x + 395, ry, list_x + 480, ry + row_h - 2};
                DrawTextW(memDC, it.size_str.c_str(), -1, &r3, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
                RECT r4 = {list_x + 485, ry, list_x + list_w - 10, ry + row_h - 2};
                DrawTextW(memDC, it.modified.c_str(), -1, &r4, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                ry += row_h;
            }

            // Right Panel: Live Hover Text Preview Card + SubDirTip Card + Native SHA-256 Card
            int rx = list_x + list_w;
            g.DrawLine(&divPen, static_cast<float>(rx), static_cast<float>(content_y),
                       static_cast<float>(rx), static_cast<float>(content_y + content_h));
            Gdiplus::SolidBrush rightBg(ToGpColor(pal.surface_sidebar));
            g.FillRectangle(&rightBg, rx + 1, content_y, right_w - 1, content_h);

            // Card 1: Hover Preview Tooltip Card
            int cx = rx + 14;
            int cw = right_w - 28;
            int cy = content_y + 14;
            int ch1 = 215;
            Gdiplus::SolidBrush cardBg(ToGpColor(pal.surface_card));
            FillRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy),
                            static_cast<float>(cw), static_cast<float>(ch1), 8.0f, cardBg);
            StrokeRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy),
                              static_cast<float>(cw), static_cast<float>(ch1), 8.0f, inpBorder);

            SelectObject(memDC, font_bold);
            SetTextColor(memDC, pal.accent);
            RECT pHdr = {cx + 12, cy + 8, cx + cw - 12, cy + 28};
            DrawTextW(memDC, L"Hover Preview Tooltip  —  CMakeLists.txt", -1, &pHdr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            g.DrawLine(&divPen, static_cast<float>(cx + 10), static_cast<float>(cy + 32),
                       static_cast<float>(cx + cw - 10), static_cast<float>(cy + 32));

            SelectObject(memDC, font_mono);
            SetTextColor(memDC, pal.text_secondary);
            const wchar_t* sample_code =
                L"cmake_minimum_required(VERSION 3.16)\n"
                L"project(QTTabBarNative LANGUAGES C CXX)\n"
                L"set(CMAKE_CXX_STANDARD 20)\n"
                L"# Zero-dependency Win32 COM DeskBand\n"
                L"add_library(QTTabBar SHARED\n"
                L"  src/shell/band_objects.cpp\n"
                L"  src/shell/hook_engine.cpp\n"
                L"  src/ui/tab_strip.cpp\n"
                L"  src/ui/button_bar.cpp)";
            RECT pBody = {cx + 12, cy + 38, cx + cw - 12, cy + ch1 - 26};
            DrawTextW(memDC, sample_code, -1, &pBody, DT_LEFT | DT_TOP | DT_NOPREFIX);

            SelectObject(memDC, font_small);
            SetTextColor(memDC, pal.text_muted);
            RECT pFoot = {cx + 12, cy + ch1 - 24, cx + cw - 12, cy + ch1 - 6};
            DrawTextW(memDC, L"UTF-8  |  4.8 KB  |  0.2 ms native decode", -1, &pFoot, DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

            // Card 2: SubDirTip Flyout Card
            int cy2 = cy + ch1 + 14;
            int ch2 = 165;
            FillRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy2),
                            static_cast<float>(cw), static_cast<float>(ch2), 8.0f, cardBg);
            StrokeRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy2),
                              static_cast<float>(cw), static_cast<float>(ch2), 8.0f, inpBorder);

            SelectObject(memDC, font_bold);
            SetTextColor(memDC, pal.accent);
            RECT sHdr = {cx + 12, cy2 + 8, cx + cw - 12, cy2 + 28};
            DrawTextW(memDC, L"SubDirTip Flyout  —  src\\", -1, &sHdr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            g.DrawLine(&divPen, static_cast<float>(cx + 10), static_cast<float>(cy2 + 32),
                       static_cast<float>(cx + cw - 10), static_cast<float>(cy2 + 32));

            const wchar_t* sdt_rows[] = {
                L"core\\   (config, tab_model, groups, apps, hash, i18n)",
                L"shell\\  (COM DeskBands, BHO, ContextMenu, MinHook)",
                L"ui\\     (TabStrip, ButtonBar, Options, Hash, Popups)",
                L"app\\    (QTTabBarManager.exe CLI & Workbench)"
            };
            int sy = cy2 + 38;
            for (int i = 0; i < 4; ++i) {
                if (i == 1) {
                    Gdiplus::SolidBrush hbr(ToGpColor(pal.button_hover));
                    FillRoundedRect(g, static_cast<float>(cx + 8), static_cast<float>(sy),
                                    static_cast<float>(cw - 16), 26.0f, 4.0f, hbr);
                }
                DrawVectorIcon(g, VectorIcon::Folder, static_cast<float>(cx + 14),
                               static_cast<float>(sy + 6), 13.0f,
                               ToGpColor(pal.text_secondary), ToGpColor(pal.folder_amber));
                SelectObject(memDC, i == 1 ? font_bold : font);
                SetTextColor(memDC, pal.text_primary);
                RECT sr = {cx + 34, sy, cx + cw - 12, sy + 26};
                DrawTextW(memDC, sdt_rows[i], -1, &sr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                sy += 29;
            }

            // Card 3: Built-in Native Crypto Hasher & COM Status
            int cy3 = cy2 + ch2 + 14;
            int ch3 = std::max(90, (content_y + content_h) - cy3 - 14);
            if (ch3 >= 80) {
                FillRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy3),
                                static_cast<float>(cw), static_cast<float>(ch3), 8.0f, cardBg);
                StrokeRoundedRect(g, static_cast<float>(cx), static_cast<float>(cy3),
                                  static_cast<float>(cw), static_cast<float>(ch3), 8.0f, inpBorder);
                SelectObject(memDC, font_bold);
                SetTextColor(memDC, pal.accent);
                RECT hHdr = {cx + 12, cy3 + 8, cx + cw - 12, cy3 + 28};
                DrawTextW(memDC, L"Native File Hasher & Shell COM Status", -1, &hHdr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                SelectObject(memDC, font_small);
                SetTextColor(memDC, pal.text_secondary);
                std::wstring sha = Utf8ToWide(ComputeStringHash(HashAlgorithm::SHA256, "QTTabBarNative-2.0.0"));
                std::wstring info =
                    L"COM CLSIDs: TabBar, ButtonBar, Desktop, BHO, CtxMenu\n"
                    L"SHA-256: " + sha.substr(0, 32) + L"...";
                RECT hBody = {cx + 12, cy3 + 34, cx + cw - 12, cy3 + ch3 - 8};
                DrawTextW(memDC, info.c_str(), -1, &hBody, DT_LEFT | DT_TOP | DT_NOPREFIX);
            }

            // Bottom Status Bar
            int st_y = h - status_h;
            Gdiplus::SolidBrush stBg(ToGpColor(pal.rebar_bg));
            g.FillRectangle(&stBg, 0, st_y, w, status_h);
            g.DrawLine(&divPen, 0.0f, static_cast<float>(st_y), static_cast<float>(w), static_cast<float>(st_y));
            SelectObject(memDC, font_small);
            SetTextColor(memDC, pal.text_secondary);
            RECT st_rc = {14, st_y, w - 14, h};
            DrawTextW(memDC, status_text.c_str(), -1, &st_rc, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

            SelectObject(memDC, oldF);
        }

        BitBlt(hdc, 0, top_y, w, h - top_y, memDC, 0, top_y, SRCCOPY);
        SelectObject(memDC, oldBmp);
        DeleteObject(bmp);
        DeleteDC(memDC);
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        WorkbenchApp* self = nullptr;
        if (msg == WM_NCCREATE) {
            self = reinterpret_cast<WorkbenchApp*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd = hwnd;
        } else {
            self = reinterpret_cast<WorkbenchApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
            case WM_SIZE:
                self->Layout(LOWORD(lp), HIWORD(lp));
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;

            case WM_ERASEBKGND:
                return 1;

            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(hwnd, &ps);
                RECT rc{};
                GetClientRect(hwnd, &rc);
                self->PaintExplorerBody(hdc, rc);
                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_PRINTCLIENT: {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                self->PaintExplorerBody(reinterpret_cast<HDC>(wp), rc);
                return 0;
            }

            case WM_TIMER:
                if (wp == 1) {
                    self->button_bar.SetClockText(self->CurrentClockString());
                } else if (wp == 2 && !self->shot_path.empty()) {
                    KillTimer(hwnd, 2);
                    SaveWindowToPng(hwnd, self->shot_path);
                    PostQuitMessage(0);
                }
                return 0;

            case WM_KEYDOWN:
                if (wp == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000)) {
                    if (self->switcher.IsVisible()) {
                        self->switcher.Cycle((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
                    } else {
                        self->switcher.Show(self->hinst, hwnd, self->model, self->dark_mode,
                                            [self](size_t idx) {
                                                self->model.ActivateTab(idx);
                                                self->tab_strip.Refresh();
                                                InvalidateRect(self->hwnd, nullptr, FALSE);
                                            });
                    }
                    return 0;
                }
                if (wp == 'T' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                    self->model.OpenTab(L"C:\\Users\\Dev\\Documents", TabPos::Rightmost, true, false, false);
                    self->tab_strip.Refresh();
                    return 0;
                }
                if (wp == 'W' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                    self->model.CloseTab(self->model.ActiveIndex(), TabPos::LastActive);
                    self->tab_strip.Refresh();
                    return 0;
                }
                break;

            case WM_DESTROY:
                KillTimer(hwnd, 1);
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    int Run(HINSTANCE hi, bool start_dark, const std::wstring& capture_png) {
        hinst     = hi;
        shot_path = capture_png;
        EnsureGdiPlus();
        SeedDemoWorkspace();

        WNDCLASSEXW wc{};
        wc.cbSize        = sizeof(wc);
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = &WndProc;
        wc.hInstance     = hinst;
        wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"QTTabBarNative_Workbench";
        RegisterClassExW(&wc);

        int w = 1280, h = 760;
        int x = std::max(0, (GetSystemMetrics(SM_CXSCREEN) - w) / 2);
        int y = std::max(0, (GetSystemMetrics(SM_CYSCREEN) - h) / 2);

        hwnd = CreateWindowExW(0, wc.lpszClassName,
                               L"QTTabBar Revisited v" QTTABBAR_VERSION_WSTR L" — Native C++20 Explorer Workbench",
                               WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
                               x, y, w, h, nullptr, nullptr, hinst, this);
        if (!hwnd) return 1;

        dpi        = GetWindowDpiSafe(hwnd);
        font       = CreateUiFont(9, dpi, false);
        font_bold  = CreateUiFont(9, dpi, true);
        font_mono  = CreateUiFont(9, dpi, false, L"Consolas");
        font_small = CreateUiFont(8, dpi, false);

        RECT rc{};
        GetClientRect(hwnd, &rc);
        int cw = rc.right - rc.left;
        int ch = rc.bottom - rc.top;

        button_bar.Create(hwnd, hinst, 0, 0, cw, 34);
        tab_strip.Create(hwnd, hinst, 0, 34, cw, 38);
        tab_strip.SetModel(&model);
        button_bar.SetClockText(CurrentClockString());
        ApplyTheme(start_dark);
        Layout(cw, ch);

        tab_strip.on_tab_activated = [this](size_t) {
            if (auto* t = model.ActiveTab()) {
                button_bar.SetLockedState(t->locked);
                status_text = L"Active tab: " + t->path + L"  |  " + std::to_wstring(model.Count()) + L" tabs open";
            }
            InvalidateRect(hwnd, nullptr, FALSE);
        };
        tab_strip.on_open_new_tab = [this](const std::wstring& path) {
            model.OpenTab(path, TabPos::Rightmost, true, false, false);
            model.UpdateAmbiguousTitles(true, false);
            tab_strip.Refresh();
            InvalidateRect(hwnd, nullptr, FALSE);
        };
        tab_strip.on_action = [this](BindAction act, int tab_idx) {
            size_t idx = (tab_idx >= 0) ? static_cast<size_t>(tab_idx) : model.ActiveIndex();
            switch (act) {
                case BindAction::CloseTab:          model.CloseTab(idx); break;
                case BindAction::CloseAllButThis:   model.CloseAllBut(idx); break;
                case BindAction::CloseLeftTab:      model.CloseLeft(idx); break;
                case BindAction::CloseRightTab:     model.CloseRight(idx); break;
                case BindAction::LockTab:           model.ToggleLock(idx); break;
                case BindAction::CloneTab:          model.CloneTab(idx, true); break;
                case BindAction::RestoreLastClosed: model.RestoreLastClosed(); break;
                case BindAction::SortTabsByName:    model.SortByName(); break;
                case BindAction::SortTabsByPath:    model.SortByPath(); break;
                case BindAction::ShowOptions:
                    options_dlg.Show(hinst, hwnd, dark_mode);
                    break;
                default: break;
            }
            model.UpdateAmbiguousTitles(true, false);
            tab_strip.Refresh();
            InvalidateRect(hwnd, nullptr, FALSE);
        };

        button_bar.on_filter_changed = [this](const std::wstring& q) {
            tab_strip.SetFilterQuery(q);
        };
        button_bar.on_button_click = [this](int32_t id, POINT pt) {
            if (id == BII_OPTION) {
                options_dlg.Show(hinst, hwnd, dark_mode);
            } else if (id == BII_TOPMOST) {
                topmost = !topmost;
                SetWindowPos(hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                button_bar.SetTopMostState(topmost);
            } else if (id == BII_LOCK) {
                model.ToggleLock(model.ActiveIndex());
                button_bar.SetLockedState(model.ActiveTab() && model.ActiveTab()->locked);
                tab_strip.Refresh();
            } else if (id == BII_CLONE) {
                model.CloneTab(model.ActiveIndex(), true);
                tab_strip.Refresh();
            } else if (id == BII_CLOSE_CURRENT) {
                model.CloseTab(model.ActiveIndex());
                tab_strip.Refresh();
            } else if (id == BII_MISCTOOL) {
                hash_dlg.Show(hinst, hwnd, {}, dark_mode);
            } else if (id == BII_WINDOWOPACITY) {
                ApplyTheme(!dark_mode);
            } else if (id == BII_GROUP) {
                HMENU m = CreatePopupMenu();
                UINT cmd = 1;
                for (const auto& g : GroupsManager::Instance().Groups()) {
                    AppendMenuW(m, MF_STRING, cmd++, g.name.c_str());
                }
                TrackPopupMenu(m, TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(m);
            }
        };

        SetTimer(hwnd, 1, 1000, nullptr);
        if (!shot_path.empty()) {
            SetTimer(hwnd, 2, 250, nullptr);
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        DeleteObject(font);
        DeleteObject(font_bold);
        DeleteObject(font_mono);
        DeleteObject(font_small);
        ShutdownGdiPlus();
        return 0;
    }
};

int InvokeDllReg(bool do_register) {
    wchar_t dir[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, dir, MAX_PATH * 2);
    std::wstring path(dir);
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) path.resize(slash + 1);
    path += L"QTTabBar.dll";

    HMODULE h = LoadLibraryW(path.c_str());
    if (!h) {
        MessageBoxW(nullptr, (L"Could not load " + path).c_str(), L"QTTabBar Manager", MB_ICONERROR);
        return 1;
    }
    using RegFn = HRESULT(STDAPICALLTYPE*)();
    auto fn = reinterpret_cast<RegFn>(GetProcAddress(h, do_register ? "DllRegisterServer" : "DllUnregisterServer"));
    HRESULT hr = fn ? fn() : E_FAIL;
    FreeLibrary(h);
    return SUCCEEDED(hr) ? 0 : 2;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool dark = IsSystemDarkMode();
    bool explicit_theme = false;
    std::wstring shot_path;
    bool open_options = false;
    bool open_hash = false;
    std::vector<std::wstring> hash_files;

    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];
        if (arg == L"--register") {
            LocalFree(argv);
            return InvokeDllReg(true);
        }
        if (arg == L"--unregister") {
            LocalFree(argv);
            return InvokeDllReg(false);
        }
        if (arg == L"--dark")  { dark = true;  explicit_theme = true; }
        if (arg == L"--light") { dark = false; explicit_theme = true; }
        if (arg == L"--options") { open_options = true; }
        if (arg == L"--hash") { open_hash = true; }
        else if (open_hash) { hash_files.push_back(arg); }
        if (arg == L"--shot" && i + 1 < argc) {
            shot_path = argv[++i];
        }
        if (arg == L"--export" && i + 1 < argc) {
            LoadConfigFromRegistry(GetConfig());
            std::string json = SerializeConfigJson(GetConfig());
            FILE* f = _wfopen(argv[++i], L"wb");
            if (f) { fwrite(json.data(), 1, json.size(), f); fclose(f); }
            LocalFree(argv);
            return 0;
        }
        if (arg == L"--import" && i + 1 < argc) {
            FILE* f = _wfopen(argv[++i], L"rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long sz = ftell(f);
                rewind(f);
                if (sz > 0) {
                    std::string buf(static_cast<size_t>(sz), '\0');
                    fread(&buf[0], 1, static_cast<size_t>(sz), f);
                    Config cfg;
                    if (DeserializeConfigJson(buf, cfg)) {
                        SetConfig(cfg);
                        SaveConfigToRegistry(cfg);
                    }
                }
                fclose(f);
            }
            LocalFree(argv);
            return 0;
        }
    }
    if (argv) LocalFree(argv);

    if (open_options) {
        EnsureGdiPlus();
        OptionsDialogWnd dlg;
        dlg.Show(hinst, nullptr, dark);
        MSG msg{};
        while (dlg.Hwnd() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        ShutdownGdiPlus();
        return 0;
    }

    if (open_hash) {
        EnsureGdiPlus();
        HashDialogWnd dlg;
        dlg.Show(hinst, nullptr, hash_files, dark);
        MSG msg{};
        while (dlg.Hwnd() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        ShutdownGdiPlus();
        return 0;
    }

    if (!explicit_theme && !shot_path.empty()) dark = true;

    WorkbenchApp app;
    return app.Run(hinst, dark, shot_path);
}
