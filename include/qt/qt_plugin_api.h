// QTTabBar Native C ABI Plugin Contract (replaces managed QTPluginLib.dll)
// Pure C interface so plugins can be authored in C, C++, Rust, Zig, etc.

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define QTTABBAR_PLUGIN_API_VERSION 2

typedef enum QTPluginType {
    QT_PLUGIN_INTERACTIVE     = 0, // Toolbar button / custom item
    QT_PLUGIN_BACKGROUND      = 1, // Background event observer
    QT_PLUGIN_BACKGROUND_MULTI= 2, // Multi-instance background observer
    QT_PLUGIN_ENCODING        = 3, // Custom text encoding detector
} QTPluginType;

typedef enum QTPluginEvent {
    QT_EVENT_TAB_ADDED        = 1,
    QT_EVENT_TAB_CHANGED      = 2,
    QT_EVENT_TAB_REMOVED      = 3,
    QT_EVENT_NAVIGATION_DONE  = 4,
    QT_EVENT_SELECTION_CHANGED= 5,
    QT_EVENT_SETTINGS_CHANGED = 6,
} QTPluginEvent;

typedef struct QTPluginInfo {
    uint32_t     api_version;
    const wchar_t* id;          // Unique plugin identifier, e.g. L"org.qttabbar.clock"
    const wchar_t* name;        // Display name
    const wchar_t* author;
    const wchar_t* version;
    const wchar_t* description;
    QTPluginType type;
} QTPluginInfo;

typedef struct QTPluginHost {
    uint32_t api_version;
    void*    host_ctx;

    // Query active tab path into out_buf (returns chars written).
    int  (*get_current_path)(void* ctx, wchar_t* out_buf, int buf_chars);
    // Open a new tab at path (activate != 0 focuses it).
    int  (*open_tab)(void* ctx, const wchar_t* path, int activate);
    // Close active tab.
    int  (*close_current_tab)(void* ctx);
    // Execute a BindAction ordinal.
    int  (*execute_action)(void* ctx, int32_t bind_action);
    // Register a button label/tooltip on the ButtonBar.
    int  (*set_button_text)(void* ctx, const wchar_t* plugin_id, const wchar_t* text);
    // Log diagnostic message.
    void (*log_message)(void* ctx, const wchar_t* message);
} QTPluginHost;

typedef struct QTPluginCallbacks {
    int  (*on_open)(const QTPluginHost* host);
    void (*on_close)(void);
    void (*on_button_click)(const QTPluginHost* host, int button_index);
    void (*on_event)(const QTPluginHost* host, QTPluginEvent evt, const wchar_t* payload);
    void (*on_options)(void* parent_hwnd);
    // Optional: get dynamic button text (e.g. live clock). Returns chars written.
    int  (*query_text)(wchar_t* out_buf, int buf_chars);
} QTPluginCallbacks;

// Every native plugin DLL exports this single entry point:
//   __declspec(dllexport) int QTPlugin_Register(QTPluginInfo* out_info, QTPluginCallbacks* out_cb);
typedef int (*QTPluginRegisterFn)(QTPluginInfo* out_info, QTPluginCallbacks* out_cb);

#ifdef __cplusplus
}
#endif
