// QTTabBar Tab Groups Manager Implementation

#include "qt/qt_groups.h"
#include "qt/qt_log.h"
#include "qt/qt_version.h"
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#endif

namespace qt {

GroupsManager& GroupsManager::Instance() {
    static GroupsManager inst;
    return inst;
}

const TabGroup* GroupsManager::FindGroup(const std::wstring& name) const {
    for (const auto& g : groups_) {
        if (g.name == name) return &g;
    }
    return nullptr;
}

bool GroupsManager::AddGroup(const std::wstring& name,
                             const std::vector<std::wstring>& paths,
                             int32_t shortcut_key,
                             bool startup) {
    if (name.empty() || FindGroup(name) != nullptr) return false;
    TabGroup g;
    g.name         = name;
    g.paths        = paths;
    g.shortcut_key = shortcut_key;
    g.startup      = startup;
    groups_.push_back(std::move(g));
    return true;
}

bool GroupsManager::RemoveGroup(const std::wstring& name) {
    auto it = std::remove_if(groups_.begin(), groups_.end(),
                             [&](const TabGroup& g) { return g.name == name; });
    if (it == groups_.end()) return false;
    groups_.erase(it, groups_.end());
    return true;
}

bool GroupsManager::AppendPathToGroup(const std::wstring& name, const std::wstring& path) {
    for (auto& g : groups_) {
        if (g.name == name) {
            g.paths.push_back(path);
            return true;
        }
    }
    return false;
}

void GroupsManager::SetGroups(std::vector<TabGroup> groups) {
    groups_ = std::move(groups);
}

void GroupsManager::LoadFromRegistry() {
    groups_.clear();
#ifdef _WIN32
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, reg::kGroups, 0, KEY_READ, &hRoot) != ERROR_SUCCESS) {
        return;
    }
    for (int i = 0;; ++i) {
        std::wstring sub = std::to_wstring(i);
        HKEY hGrp = nullptr;
        if (RegOpenKeyExW(hRoot, sub.c_str(), 0, KEY_READ, &hGrp) != ERROR_SUCCESS) break;

        wchar_t buf[1024] = {};
        DWORD sz = sizeof(buf), type = 0;
        if (RegQueryValueExW(hGrp, L"", nullptr, &type, reinterpret_cast<BYTE*>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ) {
            TabGroup g;
            g.name = buf;

            DWORD keyVal = 0;
            sz = sizeof(keyVal);
            if (RegQueryValueExW(hGrp, L"key", nullptr, &type, reinterpret_cast<BYTE*>(&keyVal), &sz) == ERROR_SUCCESS &&
                type == REG_DWORD) {
                g.shortcut_key = static_cast<int32_t>(keyVal);
            }

            sz = sizeof(buf);
            if (RegQueryValueExW(hGrp, L"startup", nullptr, &type, reinterpret_cast<BYTE*>(buf), &sz) == ERROR_SUCCESS) {
                g.startup = true;
            }

            for (int j = 0;; ++j) {
                std::wstring jname = std::to_wstring(j);
                sz = sizeof(buf);
                if (RegQueryValueExW(hGrp, jname.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(buf), &sz) != ERROR_SUCCESS ||
                    type != REG_SZ) {
                    break;
                }
                g.paths.emplace_back(buf);
            }
            groups_.push_back(std::move(g));
        }
        RegCloseKey(hGrp);
    }
    RegCloseKey(hRoot);
#endif
}

void GroupsManager::SaveToRegistry() const {
#ifdef _WIN32
    RegDeleteTreeW(HKEY_CURRENT_USER, reg::kGroups);
    HKEY hRoot = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, reg::kGroups, 0, nullptr, 0,
                        KEY_WRITE, nullptr, &hRoot, nullptr) != ERROR_SUCCESS) {
        return;
    }
    for (size_t i = 0; i < groups_.size(); ++i) {
        const auto& g = groups_[i];
        std::wstring sub = std::to_wstring(i);
        HKEY hGrp = nullptr;
        if (RegCreateKeyExW(hRoot, sub.c_str(), 0, nullptr, 0,
                            KEY_WRITE, nullptr, &hGrp, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(hGrp, L"", 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(g.name.c_str()),
                           static_cast<DWORD>((g.name.size() + 1) * sizeof(wchar_t)));
            if (g.shortcut_key != 0) {
                DWORD k = static_cast<DWORD>(g.shortcut_key);
                RegSetValueExW(hGrp, L"key", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&k), sizeof(k));
            }
            if (g.startup) {
                const wchar_t empty[] = L"";
                RegSetValueExW(hGrp, L"startup", 0, REG_SZ, reinterpret_cast<const BYTE*>(empty), sizeof(empty));
            }
            for (size_t j = 0; j < g.paths.size(); ++j) {
                std::wstring jname = std::to_wstring(j);
                RegSetValueExW(hGrp, jname.c_str(), 0, REG_SZ,
                               reinterpret_cast<const BYTE*>(g.paths[j].c_str()),
                               static_cast<DWORD>((g.paths[j].size() + 1) * sizeof(wchar_t)));
            }
            RegCloseKey(hGrp);
        }
    }
    RegCloseKey(hRoot);
#endif
}

} // namespace qt
