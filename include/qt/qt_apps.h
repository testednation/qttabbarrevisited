// QTTabBar User Applications Launcher Manager
// Supports nested app folders and QTTabBar variable macros (%cd%, %c%, %d%, %f%, %s%).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace qt {

struct UserApp {
    std::wstring name;
    std::wstring path;
    std::wstring args;
    std::wstring working_dir;
    int32_t      shortcut_key   = 0;
    int32_t      children_count = -1; // -1 => executable app; >= 0 => folder with N children

    bool IsFolder() const { return children_count >= 0; }
};

struct AppExecContext {
    std::wstring              current_dir;
    std::vector<std::wstring> selected_files;
    std::vector<std::wstring> selected_dirs;
};

struct ExpandedCommand {
    std::wstring path;
    std::wstring args;
    std::wstring working_dir;
};

class AppsManager {
public:
    static AppsManager& Instance();

    void LoadFromRegistry();
    void SaveToRegistry() const;

    const std::vector<UserApp>& Apps() const { return apps_; }
    void SetApps(std::vector<UserApp> apps) { apps_ = std::move(apps); }
    void AddApp(const UserApp& app) { apps_.push_back(app); }
    void Clear() { apps_.clear(); }

    // Expands %cd%, %c%, %d%, %f%, %s% (case-insensitive) matching classic QTTabBar rules.
    static ExpandedCommand ExpandVariables(const UserApp& app, const AppExecContext& ctx);

    // Executes the app on Windows via ShellExecuteExW (returns true on launch).
    static bool Execute(const UserApp& app, const AppExecContext& ctx, void* owner_hwnd = nullptr);

private:
    std::vector<UserApp> apps_;
};

} // namespace qt
