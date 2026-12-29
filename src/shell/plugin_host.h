// QTTabBar Native C ABI Plugin Host (Loads native *.dll plugins)

#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "qt/qt_plugin_api.h"

namespace qt {

struct LoadedPlugin {
    HMODULE           module = nullptr;
    std::wstring      dll_path;
    std::wstring      id;
    std::wstring      name;
    std::wstring      author;
    std::wstring      version;
    std::wstring      description;
    QTPluginType      type = QT_PLUGIN_INTERACTIVE;
    QTPluginCallbacks cb{};
    bool              enabled = true;
};

class PluginHost {
public:
    static PluginHost& Instance();

    void SetHostCallbacks(const QTPluginHost& host);
    size_t LoadPluginsFromDirectory(const std::wstring& dir_path);
    bool LoadPluginDll(const std::wstring& dll_path);
    void UnloadAll();

    void NotifyEvent(QTPluginEvent evt, const std::wstring& payload);
    bool InvokeButton(const std::wstring& plugin_id, int button_index = 0);
    std::wstring QueryDynamicText(const std::wstring& plugin_id) const;

    const std::vector<LoadedPlugin>& Plugins() const { return plugins_; }

private:
    PluginHost() = default;
    ~PluginHost() { UnloadAll(); }

    QTPluginHost              host_{};
    std::vector<LoadedPlugin> plugins_;
};

} // namespace qt
