// QTTabBar Native Win32 / GDI+ Theme & Vector Icon Engine
// Supports automatic Windows 10/11 Dark & Light themes, DPI scaling, and crisp vector glyphs.

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <windows.h>
#include <objidl.h>
#include <propidl.h>
using std::min;
using std::max;
#include <gdiplus.h>
#include <string>
#include "qt/qt_config.h"

namespace qt::ui {

struct UiPalette {
    bool     dark = false;
    COLORREF rebar_bg;
    COLORREF tab_active_bg;
    COLORREF tab_inactive_bg;
    COLORREF tab_hover_bg;
    COLORREF tab_border;
    COLORREF accent;
    COLORREF text_primary;
    COLORREF text_secondary;
    COLORREF text_muted;
    COLORREF button_hover;
    COLORREF button_pressed;
    COLORREF surface_card;
    COLORREF surface_sidebar;
    COLORREF surface_input;
    COLORREF divider;
    COLORREF danger;
    COLORREF lock_gold;
    COLORREF folder_amber;
};

enum class VectorIcon {
    Folder,
    Lock,
    Close,
    Plus,
    Back,
    Forward,
    Groups,
    Recent,
    Apps,
    NewWindow,
    Clone,
    Copy,
    TopMost,
    CloseOthers,
    UpLevel,
    Refresh,
    Search,
    Opacity,
    Options,
    Hash,
    ChevronDown,
};

// Initialize / shutdown GDI+ (ref-counted safe across DLL & EXE).
void EnsureGdiPlus();
void ShutdownGdiPlus();

// Detect Windows 10/11 dark mode via HKCU\...\Personalize\AppsUseLightTheme.
bool IsSystemDarkMode();
UiPalette MakePalette(bool dark);

// DPI scaling helpers (safe on XP/7/10/11 via dynamic GetDpiForWindow lookup).
UINT GetWindowDpiSafe(HWND hwnd);
int  ScaleDpi(int px, UINT dpi);

// Font factory (Segoe UI with fallback).
HFONT CreateUiFont(int pt_size, UINT dpi, bool bold = false, const wchar_t* face = L"Segoe UI");

// GDI+ helpers
Gdiplus::Color ToGpColor(COLORREF c, BYTE alpha = 255);
void FillRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                     const Gdiplus::Brush& brush);
void StrokeRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                       const Gdiplus::Pen& pen);
void FillTopRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                        const Gdiplus::Brush& brush);

// Crisp resolution-independent vector icon renderer (zero font-glyph box issues).
void DrawVectorIcon(Gdiplus::Graphics& g, VectorIcon icon, float x, float y, float size,
                    Gdiplus::Color color, Gdiplus::Color accent_color = Gdiplus::Color(255, 0, 120, 212));

// Save an HWND client area (rendered cleanly via WM_PRINTCLIENT/BitBlt) directly to PNG via GDI+.
bool SaveWindowToPng(HWND hwnd, const std::wstring& png_path);

} // namespace qt::ui
