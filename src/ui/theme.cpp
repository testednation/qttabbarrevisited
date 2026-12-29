// QTTabBar Native Win32 / GDI+ Theme & Vector Icon Implementation

#include "theme.h"
#include "qt/qt_version.h"
#include <cmath>
#include <vector>

namespace qt::ui {

namespace {
ULONG_PTR g_gdiplus_token = 0;
LONG      g_gdiplus_refs  = 0;

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);

bool GetEncoderClsid(const wchar_t* mime, CLSID* pClsid) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buf(size);
    auto* info = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    if (Gdiplus::GetImageEncoders(num, size, info) != Gdiplus::Ok) return false;
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(info[i].MimeType, mime) == 0) {
            *pClsid = info[i].Clsid;
            return true;
        }
    }
    return false;
}

} // namespace

void EnsureGdiPlus() {
    if (InterlockedIncrement(&g_gdiplus_refs) == 1) {
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&g_gdiplus_token, &input, nullptr);
    }
}

void ShutdownGdiPlus() {
    if (InterlockedDecrement(&g_gdiplus_refs) == 0 && g_gdiplus_token != 0) {
        Gdiplus::GdiplusShutdown(g_gdiplus_token);
        g_gdiplus_token = 0;
    }
}

bool IsSystemDarkMode() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, reg::kPersonalize, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD val = 1, sz = sizeof(val), type = 0;
    bool dark = false;
    if (RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, &type,
                         reinterpret_cast<BYTE*>(&val), &sz) == ERROR_SUCCESS && type == REG_DWORD) {
        dark = (val == 0);
    }
    RegCloseKey(hKey);
    return dark;
}

UiPalette MakePalette(bool dark) {
    UiPalette p{};
    p.dark = dark;
    if (dark) {
        p.rebar_bg        = RGB(28, 28, 30);
        p.tab_active_bg   = RGB(45, 45, 48);
        p.tab_inactive_bg = RGB(34, 34, 37);
        p.tab_hover_bg    = RGB(52, 52, 56);
        p.tab_border      = RGB(64, 64, 70);
        p.accent          = RGB(76, 194, 255);
        p.text_primary    = RGB(243, 243, 245);
        p.text_secondary  = RGB(194, 196, 202);
        p.text_muted      = RGB(138, 142, 150);
        p.button_hover    = RGB(58, 58, 64);
        p.button_pressed  = RGB(72, 72, 80);
        p.surface_card    = RGB(36, 36, 40);
        p.surface_sidebar = RGB(24, 24, 27);
        p.surface_input   = RGB(44, 44, 49);
        p.divider         = RGB(58, 58, 64);
        p.danger          = RGB(232, 85, 85);
        p.lock_gold       = RGB(245, 197, 66);
        p.folder_amber    = RGB(242, 192, 86);
    } else {
        p.rebar_bg        = RGB(243, 244, 246);
        p.tab_active_bg   = RGB(255, 255, 255);
        p.tab_inactive_bg = RGB(235, 237, 240);
        p.tab_hover_bg    = RGB(247, 248, 250);
        p.tab_border      = RGB(209, 213, 219);
        p.accent          = RGB(0, 103, 192);
        p.text_primary    = RGB(24, 24, 27);
        p.text_secondary  = RGB(75, 85, 99);
        p.text_muted      = RGB(115, 122, 134);
        p.button_hover    = RGB(226, 230, 236);
        p.button_pressed  = RGB(212, 218, 226);
        p.surface_card    = RGB(255, 255, 255);
        p.surface_sidebar = RGB(246, 247, 249);
        p.surface_input   = RGB(255, 255, 255);
        p.divider         = RGB(222, 226, 232);
        p.danger          = RGB(209, 52, 56);
        p.lock_gold       = RGB(202, 138, 4);
        p.folder_amber    = RGB(224, 162, 34);
    }
    return p;
}

UINT GetWindowDpiSafe(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        auto fn = reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user32, "GetDpiForWindow"));
        if (fn && hwnd) {
            UINT d = fn(hwnd);
            if (d >= 72) return d;
        }
    }
    HDC hdc = GetDC(hwnd);
    UINT dpi = hdc ? static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX)) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    return dpi >= 72 ? dpi : 96;
}

int ScaleDpi(int px, UINT dpi) {
    return MulDiv(px, static_cast<int>(dpi), 96);
}

HFONT CreateUiFont(int pt_size, UINT dpi, bool bold, const wchar_t* face) {
    LOGFONTW lf{};
    lf.lfHeight  = -MulDiv(pt_size, static_cast<int>(dpi), 72);
    lf.lfWeight  = bold ? FW_SEMIBOLD : FW_NORMAL;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face ? face : L"Segoe UI", LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

Gdiplus::Color ToGpColor(COLORREF c, BYTE alpha) {
    return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void BuildRoundedPath(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = r * 2.0f;
    if (d > w) d = w;
    if (d > h) d = h;
    if (d <= 0.5f) {
        path.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void FillRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                     const Gdiplus::Brush& brush) {
    Gdiplus::GraphicsPath path;
    BuildRoundedPath(path, x, y, w, h, r);
    g.FillPath(&brush, &path);
}

void StrokeRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                       const Gdiplus::Pen& pen) {
    Gdiplus::GraphicsPath path;
    BuildRoundedPath(path, x, y, w, h, r);
    g.DrawPath(&pen, &path);
}

void FillTopRoundedRect(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                        const Gdiplus::Brush& brush) {
    Gdiplus::GraphicsPath path;
    float d = r * 2.0f;
    if (d > w) d = w;
    if (d > h) d = h;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddLine(x + w, y + h, x, y + h);
    path.CloseFigure();
    g.FillPath(&brush, &path);
}

void DrawVectorIcon(Gdiplus::Graphics& g, VectorIcon icon, float x, float y, float s,
                    Gdiplus::Color color, Gdiplus::Color accent) {
    Gdiplus::Pen pen(color, std::max(1.3f, s * 0.105f));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush br(color);
    Gdiplus::SolidBrush accBr(accent);

    switch (icon) {
        case VectorIcon::Folder: {
            Gdiplus::GraphicsPath p;
            p.AddLine(x + s*0.08f, y + s*0.20f, x + s*0.40f, y + s*0.20f);
            p.AddLine(x + s*0.40f, y + s*0.20f, x + s*0.50f, y + s*0.32f);
            p.AddLine(x + s*0.50f, y + s*0.32f, x + s*0.92f, y + s*0.32f);
            p.AddLine(x + s*0.92f, y + s*0.32f, x + s*0.92f, y + s*0.84f);
            p.AddLine(x + s*0.92f, y + s*0.84f, x + s*0.08f, y + s*0.84f);
            p.CloseFigure();
            g.FillPath(&accBr, &p);
            Gdiplus::Pen outline(Gdiplus::Color(90, 0, 0, 0), 1.0f);
            g.DrawPath(&outline, &p);
            break;
        }
        case VectorIcon::Lock: {
            Gdiplus::Pen lp(accent, std::max(1.3f, s * 0.12f));
            g.DrawArc(&lp, x + s*0.26f, y + s*0.14f, s*0.48f, s*0.48f, 180.0f, 180.0f);
            FillRoundedRect(g, x + s*0.18f, y + s*0.42f, s*0.64f, s*0.44f, s*0.10f, accBr);
            break;
        }
        case VectorIcon::Close: {
            float m = s * 0.24f;
            g.DrawLine(&pen, x + m, y + m, x + s - m, y + s - m);
            g.DrawLine(&pen, x + s - m, y + m, x + m, y + s - m);
            break;
        }
        case VectorIcon::Plus: {
            float m = s * 0.20f;
            float mid = s * 0.50f;
            g.DrawLine(&pen, x + mid, y + m, x + mid, y + s - m);
            g.DrawLine(&pen, x + m, y + mid, x + s - m, y + mid);
            break;
        }
        case VectorIcon::Back: {
            float mid = y + s * 0.50f;
            g.DrawLine(&pen, x + s*0.80f, mid, x + s*0.22f, mid);
            g.DrawLine(&pen, x + s*0.48f, y + s*0.24f, x + s*0.20f, mid);
            g.DrawLine(&pen, x + s*0.48f, y + s*0.76f, x + s*0.20f, mid);
            break;
        }
        case VectorIcon::Forward: {
            float mid = y + s * 0.50f;
            g.DrawLine(&pen, x + s*0.20f, mid, x + s*0.78f, mid);
            g.DrawLine(&pen, x + s*0.52f, y + s*0.24f, x + s*0.80f, mid);
            g.DrawLine(&pen, x + s*0.52f, y + s*0.76f, x + s*0.80f, mid);
            break;
        }
        case VectorIcon::UpLevel: {
            float mid = x + s * 0.50f;
            g.DrawLine(&pen, mid, y + s*0.80f, mid, y + s*0.22f);
            g.DrawLine(&pen, x + s*0.24f, y + s*0.48f, mid, y + s*0.20f);
            g.DrawLine(&pen, x + s*0.76f, y + s*0.48f, mid, y + s*0.20f);
            break;
        }
        case VectorIcon::Groups: {
            StrokeRoundedRect(g, x + s*0.14f, y + s*0.16f, s*0.52f, s*0.46f, 2.0f, pen);
            Gdiplus::Pen p2(accent, std::max(1.3f, s * 0.105f));
            StrokeRoundedRect(g, x + s*0.34f, y + s*0.36f, s*0.52f, s*0.46f, 2.0f, p2);
            break;
        }
        case VectorIcon::Recent: {
            g.DrawEllipse(&pen, x + s*0.14f, y + s*0.14f, s*0.72f, s*0.72f);
            g.DrawLine(&pen, x + s*0.50f, y + s*0.30f, x + s*0.50f, y + s*0.52f);
            g.DrawLine(&pen, x + s*0.50f, y + s*0.52f, x + s*0.68f, y + s*0.62f);
            break;
        }
        case VectorIcon::Apps: {
            float b = s * 0.24f;
            FillRoundedRect(g, x + s*0.16f, y + s*0.16f, b, b, 2.0f, br);
            FillRoundedRect(g, x + s*0.56f, y + s*0.16f, b, b, 2.0f, accBr);
            FillRoundedRect(g, x + s*0.16f, y + s*0.56f, b, b, 2.0f, br);
            FillRoundedRect(g, x + s*0.56f, y + s*0.56f, b, b, 2.0f, br);
            break;
        }
        case VectorIcon::NewWindow: {
            StrokeRoundedRect(g, x + s*0.14f, y + s*0.18f, s*0.72f, s*0.64f, 2.0f, pen);
            g.DrawLine(&pen, x + s*0.16f, y + s*0.36f, x + s*0.84f, y + s*0.36f);
            break;
        }
        case VectorIcon::Clone:
        case VectorIcon::Copy: {
            StrokeRoundedRect(g, x + s*0.16f, y + s*0.28f, s*0.48f, s*0.56f, 2.0f, pen);
            StrokeRoundedRect(g, x + s*0.36f, y + s*0.14f, s*0.48f, s*0.56f, 2.0f, pen);
            break;
        }
        case VectorIcon::TopMost: {
            g.DrawLine(&pen, x + s*0.20f, y + s*0.22f, x + s*0.80f, y + s*0.22f);
            g.DrawLine(&pen, x + s*0.50f, y + s*0.32f, x + s*0.50f, y + s*0.82f);
            g.DrawLine(&pen, x + s*0.30f, y + s*0.52f, x + s*0.50f, y + s*0.32f);
            g.DrawLine(&pen, x + s*0.70f, y + s*0.52f, x + s*0.50f, y + s*0.32f);
            break;
        }
        case VectorIcon::CloseOthers: {
            StrokeRoundedRect(g, x + s*0.14f, y + s*0.20f, s*0.72f, s*0.60f, 2.0f, pen);
            g.DrawLine(&pen, x + s*0.35f, y + s*0.38f, x + s*0.65f, y + s*0.64f);
            g.DrawLine(&pen, x + s*0.65f, y + s*0.38f, x + s*0.35f, y + s*0.64f);
            break;
        }
        case VectorIcon::Refresh: {
            g.DrawArc(&pen, x + s*0.16f, y + s*0.16f, s*0.68f, s*0.68f, -45.0f, 290.0f);
            g.DrawLine(&pen, x + s*0.76f, y + s*0.18f, x + s*0.82f, y + s*0.36f);
            g.DrawLine(&pen, x + s*0.62f, y + s*0.34f, x + s*0.82f, y + s*0.36f);
            break;
        }
        case VectorIcon::Search: {
            g.DrawEllipse(&pen, x + s*0.14f, y + s*0.14f, s*0.50f, s*0.50f);
            g.DrawLine(&pen, x + s*0.58f, y + s*0.58f, x + s*0.84f, y + s*0.84f);
            break;
        }
        case VectorIcon::Opacity: {
            g.DrawEllipse(&pen, x + s*0.16f, y + s*0.16f, s*0.68f, s*0.68f);
            Gdiplus::SolidBrush half(Gdiplus::Color(140, accent.GetR(), accent.GetG(), accent.GetB()));
            g.FillPie(&half, x + s*0.16f, y + s*0.16f, s*0.68f, s*0.68f, -90.0f, 180.0f);
            break;
        }
        case VectorIcon::Options: {
            g.DrawEllipse(&pen, x + s*0.32f, y + s*0.32f, s*0.36f, s*0.36f);
            for (int i = 0; i < 8; ++i) {
                float a = static_cast<float>(i) * 3.14159265f / 4.0f;
                float cx = x + s * 0.50f, cy = y + s * 0.50f;
                g.DrawLine(&pen, cx + std::cos(a) * s * 0.28f, cy + std::sin(a) * s * 0.28f,
                           cx + std::cos(a) * s * 0.42f, cy + std::sin(a) * s * 0.42f);
            }
            break;
        }
        case VectorIcon::Hash: {
            g.DrawLine(&pen, x + s*0.34f, y + s*0.16f, x + s*0.26f, y + s*0.84f);
            g.DrawLine(&pen, x + s*0.72f, y + s*0.16f, x + s*0.64f, y + s*0.84f);
            g.DrawLine(&pen, x + s*0.16f, y + s*0.36f, x + s*0.84f, y + s*0.36f);
            g.DrawLine(&pen, x + s*0.14f, y + s*0.64f, x + s*0.82f, y + s*0.64f);
            break;
        }
        case VectorIcon::ChevronDown: {
            g.DrawLine(&pen, x + s*0.22f, y + s*0.36f, x + s*0.50f, y + s*0.66f);
            g.DrawLine(&pen, x + s*0.78f, y + s*0.36f, x + s*0.50f, y + s*0.66f);
            break;
        }
    }
}

bool SaveWindowToPng(HWND hwnd, const std::wstring& png_path) {
    if (!hwnd) return false;
    EnsureGdiPlus();

    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return false;

    HDC screenDC = GetDC(hwnd);
    HDC memDC = CreateCompatibleDC(screenDC);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = w;
    bmi.bmiHeader.biHeight      = -h; // top-down
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hBmp = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp) {
        DeleteDC(memDC);
        ReleaseDC(hwnd, screenDC);
        return false;
    }

    HGDIOBJ oldBmp = SelectObject(memDC, hBmp);
    // Paint parent client area
    SendMessageW(hwnd, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memDC),
                 PRF_CLIENT | PRF_ERASEBKGND);

    // Explicitly composite every visible child window at its exact offset inside hwnd
    struct ChildCap {
        HWND root;
        HDC  dc;
        static BOOL CALLBACK EnumProc(HWND child, LPARAM lp) {
            if (!IsWindowVisible(child)) return TRUE;
            auto* c = reinterpret_cast<ChildCap*>(lp);
            RECT crc{};
            GetWindowRect(child, &crc);
            POINT pt{crc.left, crc.top};
            ScreenToClient(c->root, &pt);
            int cw = crc.right - crc.left;
            int ch = crc.bottom - crc.top;
            if (cw <= 0 || ch <= 0) return TRUE;

            HDC cdc = CreateCompatibleDC(c->dc);
            HBITMAP cbmp = CreateCompatibleBitmap(c->dc, cw, ch);
            HGDIOBJ old = SelectObject(cdc, cbmp);
            wchar_t cls[64] = {};
            GetClassNameW(child, cls, 64);
            if (wcsncmp(cls, L"QTTabBarNative_", 15) == 0) {
                SendMessageW(child, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(cdc),
                             PRF_CLIENT | PRF_ERASEBKGND);
            } else {
                SendMessageW(child, WM_PRINT, reinterpret_cast<WPARAM>(cdc),
                             PRF_CLIENT | PRF_NONCLIENT | PRF_ERASEBKGND);
            }
            BitBlt(c->dc, pt.x, pt.y, cw, ch, cdc, 0, 0, SRCCOPY);
            SelectObject(cdc, old);
            DeleteObject(cbmp);
            DeleteDC(cdc);
            return TRUE;
        }
    };
    ChildCap cap{hwnd, memDC};
    EnumChildWindows(hwnd, &ChildCap::EnumProc, reinterpret_cast<LPARAM>(&cap));

    // Ensure opaque alpha channel on GDI-drawn pixels
    auto* px = reinterpret_cast<uint32_t*>(bits);
    for (int i = 0; i < w * h; ++i) {
        px[i] |= 0xFF000000u;
    }

    CLSID pngClsid{};
    bool ok = false;
    if (GetEncoderClsid(L"image/png", &pngClsid)) {
        Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(bits));
        ok = (bmp.Save(png_path.c_str(), &pngClsid, nullptr) == Gdiplus::Ok);
    }

    SelectObject(memDC, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(memDC);
    ReleaseDC(hwnd, screenDC);
    return ok;
}

} // namespace qt::ui
