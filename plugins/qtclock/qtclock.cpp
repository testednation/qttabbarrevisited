// QTClock — Built-in Native C ABI Toolbar Clock Plugin (QTClock.dll)

#include <windows.h>
#include <cstdio>
#include <ctime>
#include "qt/qt_plugin_api.h"

namespace {

int OnOpen(const QTPluginHost* host) {
    if (host && host->log_message) {
        host->log_message(host->host_ctx, L"QTClock native plugin opened");
    }
    return 1;
}

void OnClose() {}

int QueryClockText(wchar_t* out_buf, int buf_chars) {
    if (!out_buf || buf_chars <= 0) return 0;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return swprintf(out_buf, static_cast<size_t>(buf_chars),
                    L"%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
}

void OnButtonClick(const QTPluginHost* host, int) {
    if (!host) return;
    wchar_t stamp[64] = {};
    SYSTEMTIME st{};
    GetLocalTime(&st);
    swprintf(stamp, 64, L"%04u-%02u-%02u %02u:%02u:%02u",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        size_t bytes = (wcslen(stamp) + 1) * sizeof(wchar_t);
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (h) {
            void* p = GlobalLock(h);
            if (p) { memcpy(p, stamp, bytes); GlobalUnlock(h); SetClipboardData(CF_UNICODETEXT, h); }
            else GlobalFree(h);
        }
        CloseClipboard();
    }
}

} // namespace

extern "C" __declspec(dllexport)
int QTPlugin_Register(QTPluginInfo* out_info, QTPluginCallbacks* out_cb) {
    if (!out_info || !out_cb) return 0;
    out_info->api_version = QTTABBAR_PLUGIN_API_VERSION;
    out_info->id          = L"org.qttabbar.qtclock";
    out_info->name        = L"QTClock";
    out_info->author      = L"QTTabBar Revisited";
    out_info->version     = L"2.0.0";
    out_info->description = L"Live toolbar clock; click to copy ISO timestamp to clipboard.";
    out_info->type        = QT_PLUGIN_INTERACTIVE;

    out_cb->on_open         = &OnOpen;
    out_cb->on_close        = &OnClose;
    out_cb->on_button_click = &OnButtonClick;
    out_cb->on_event        = nullptr;
    out_cb->on_options      = nullptr;
    out_cb->query_text      = &QueryClockText;
    return 1;
}
