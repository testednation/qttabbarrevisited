// QTTabBar Native C ABI Plugin Host Implementation

#include "plugin_host.h"
#include "qt/qt_log.h"

namespace qt {

PluginHost& PluginHost::Instance() {
    static PluginHost inst;
    return inst;
}

void PluginHost::SetHostCallbacks(const QTPluginHost& host) {
    host_ = host;
    host_.api_version = QTTABBAR_PLUGIN_API_VERSION;
}

bool PluginHost::LoadPluginDll(const std::wstring& dll_path) {
    HMODULE h = LoadLibraryW(dll_path.c_str());
    if (!h) {
        LogError(L"PluginHost::LoadPluginDll", L"LoadLibraryW failed for " + dll_path);
        return false;
    }

    auto regFn = reinterpret_cast<QTPluginRegisterFn>(GetProcAddress(h, "QTPlugin_Register"));
    if (!regFn) {
        FreeLibrary(h);
        return false;
    }

    QTPluginInfo info{};
    QTPluginCallbacks cb{};
    if (regFn(&info, &cb) == 0 || info.api_version != QTTABBAR_PLUGIN_API_VERSION || !info.id) {
        FreeLibrary(h);
        return false;
    }

    // Avoid duplicate IDs
    for (const auto& existing : plugins_) {
        if (existing.id == info.id) {
            FreeLibrary(h);
            return false;
        }
    }

    LoadedPlugin lp;
    lp.module      = h;
    lp.dll_path    = dll_path;
    lp.id          = info.id;
    lp.name        = info.name ? info.name : info.id;
    lp.author      = info.author ? info.author : L"";
    lp.version     = info.version ? info.version : L"1.0";
    lp.description = info.description ? info.description : L"";
    lp.type        = info.type;
    lp.cb          = cb;

    if (lp.cb.on_open) {
        lp.cb.on_open(&host_);
    }

    plugins_.push_back(std::move(lp));
    LogInfo(L"Loaded native plugin: " + plugins_.back().name);
    return true;
}

size_t PluginHost::LoadPluginsFromDirectory(const std::wstring& dir_path) {
    if (dir_path.empty()) return 0;
    std::wstring pattern = dir_path;
    if (pattern.back() != L'\\') pattern.push_back(L'\\');
    pattern += L"*.dll";

    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;

    size_t loaded = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring full = dir_path + (dir_path.back() == L'\\' ? L"" : L"\\") + fd.cFileName;
        if (LoadPluginDll(full)) ++loaded;
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
    return loaded;
}

void PluginHost::UnloadAll() {
    for (auto& p : plugins_) {
        if (p.cb.on_close) p.cb.on_close();
        if (p.module) FreeLibrary(p.module);
    }
    plugins_.clear();
}

void PluginHost::NotifyEvent(QTPluginEvent evt, const std::wstring& payload) {
    for (const auto& p : plugins_) {
        if (p.enabled && p.cb.on_event) {
            p.cb.on_event(&host_, evt, payload.c_str());
        }
    }
}

bool PluginHost::InvokeButton(const std::wstring& plugin_id, int button_index) {
    for (const auto& p : plugins_) {
        if (p.enabled && p.id == plugin_id && p.cb.on_button_click) {
            p.cb.on_button_click(&host_, button_index);
            return true;
        }
    }
    return false;
}

std::wstring PluginHost::QueryDynamicText(const std::wstring& plugin_id) const {
    for (const auto& p : plugins_) {
        if (p.enabled && p.id == plugin_id && p.cb.query_text) {
            wchar_t buf[256] = {};
            int n = p.cb.query_text(buf, 256);
            if (n > 0) return std::wstring(buf, static_cast<size_t>(n));
        }
    }
    return {};
}

} // namespace qt
