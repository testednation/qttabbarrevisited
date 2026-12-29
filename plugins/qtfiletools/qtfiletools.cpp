// QTFileTools — Built-in Native C ABI File Utilities Plugin (QTFileTools.dll)

#include <windows.h>
#include "qt/qt_plugin_api.h"
#include "qt/qt_enums.h"

namespace {

int OnOpen(const QTPluginHost* host) {
    if (host && host->log_message) {
        host->log_message(host->host_ctx, L"QTFileTools native plugin opened");
    }
    return 1;
}

void OnClose() {}

void OnButtonClick(const QTPluginHost* host, int button_index) {
    if (!host || !host->execute_action) return;
    switch (button_index) {
        case 0: host->execute_action(host->host_ctx, static_cast<int32_t>(qt::BindAction::CopySelectedPaths)); break;
        case 1: host->execute_action(host->host_ctx, static_cast<int32_t>(qt::BindAction::ChecksumSelected));  break;
        case 2: host->execute_action(host->host_ctx, static_cast<int32_t>(qt::BindAction::NewFolder));         break;
        case 3: host->execute_action(host->host_ctx, static_cast<int32_t>(qt::BindAction::OpenCmd));           break;
        default: break;
    }
}

} // namespace

extern "C" __declspec(dllexport)
int QTPlugin_Register(QTPluginInfo* out_info, QTPluginCallbacks* out_cb) {
    if (!out_info || !out_cb) return 0;
    out_info->api_version = QTTABBAR_PLUGIN_API_VERSION;
    out_info->id          = L"org.qttabbar.qtfiletools";
    out_info->name        = L"QTFileTools";
    out_info->author      = L"QTTabBar Revisited";
    out_info->version     = L"2.0.0";
    out_info->description = L"Quick file actions: Copy Paths, Checksum, New Folder, Open Terminal.";
    out_info->type        = QT_PLUGIN_INTERACTIVE;

    out_cb->on_open         = &OnOpen;
    out_cb->on_close        = &OnClose;
    out_cb->on_button_click = &OnButtonClick;
    out_cb->on_event        = nullptr;
    out_cb->on_options      = nullptr;
    out_cb->query_text      = nullptr;
    return 1;
}
