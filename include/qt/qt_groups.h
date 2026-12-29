// QTTabBar Tab Groups Manager
// Manages named groups of folder paths with startup flags and hotkeys.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace qt {

struct TabGroup {
    std::wstring              name;
    int32_t                   shortcut_key = 0;
    bool                      startup      = false;
    std::vector<std::wstring> paths;
};

class GroupsManager {
public:
    static GroupsManager& Instance();

    void LoadFromRegistry();
    void SaveToRegistry() const;

    const std::vector<TabGroup>& Groups() const { return groups_; }
    const TabGroup* FindGroup(const std::wstring& name) const;

    bool AddGroup(const std::wstring& name, const std::vector<std::wstring>& paths,
                  int32_t shortcut_key = 0, bool startup = false);
    bool RemoveGroup(const std::wstring& name);
    bool AppendPathToGroup(const std::wstring& name, const std::wstring& path);
    void SetGroups(std::vector<TabGroup> groups);
    void Clear() { groups_.clear(); }

private:
    std::vector<TabGroup> groups_;
};

} // namespace qt
