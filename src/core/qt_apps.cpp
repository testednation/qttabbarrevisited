// QTTabBar User Applications Manager Implementation

#include "qt/qt_apps.h"
#include "qt/qt_log.h"
#include "qt/qt_version.h"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

namespace qt {

namespace {

std::wstring Enquote(std::wstring p) {
    while (p.size() > 3 && p.back() == L'\\') p.pop_back();
    if (p.empty()) return {};
    return L"\"" + p + L"\"";
}

std::wstring JoinQuoted(const std::vector<std::wstring>& items) {
    std::wstring out;
    for (const auto& item : items) {
        if (item.empty()) continue;
        if (!out.empty()) out.push_back(L' ');
        out += Enquote(item);
    }
    return out;
}

std::wstring ReplaceCaseInsensitive(const std::wstring& input,
                                    const std::wstring& needle_lower,
                                    const std::wstring& replacement) {
    if (needle_lower.empty()) return input;
    std::wstring lower = ToLowerW(input);
    std::wstring out;
    out.reserve(input.size() + replacement.size());
    size_t pos = 0;
    while (pos < input.size()) {
        size_t found = lower.find(needle_lower, pos);
        if (found == std::wstring::npos) {
            out.append(input, pos, input.size() - pos);
            break;
        }
        out.append(input, pos, found - pos);
        out.append(replacement);
        pos = found + needle_lower.size();
    }
    return out;
}

} // namespace

AppsManager& AppsManager::Instance() {
    static AppsManager inst;
    return inst;
}

ExpandedCommand AppsManager::ExpandVariables(const UserApp& app, const AppExecContext& ctx) {
    std::wstring str_files = JoinQuoted(ctx.selected_files);
    std::wstring str_dirs  = JoinQuoted(ctx.selected_dirs);
    std::wstring str_both  = str_files;
    if (!str_dirs.empty()) {
        if (!str_both.empty()) str_both.push_back(L' ');
        str_both += str_dirs;
    }
    std::wstring cur_quoted = ctx.current_dir.empty() ? L"" : Enquote(ctx.current_dir);
    std::wstring first_dir  = ctx.selected_dirs.empty() ? L"" : Enquote(ctx.selected_dirs[0]);

    ExpandedCommand cmd;
    cmd.path = app.path;

    // Expand arguments
    std::wstring args = app.args;
    args = ReplaceCaseInsensitive(args, L"%cd%", !str_dirs.empty() ? str_dirs : cur_quoted);
    args = ReplaceCaseInsensitive(args, L"%c%",  cur_quoted);
    args = ReplaceCaseInsensitive(args, L"%d%",  str_dirs);
    args = ReplaceCaseInsensitive(args, L"%f%",  str_files);
    args = ReplaceCaseInsensitive(args, L"%s%",  str_both);
    cmd.args = std::move(args);

    // Expand working directory (matches QTTabBar AppsManager.cs rules)
    std::wstring work = app.working_dir;
    work = ReplaceCaseInsensitive(work, L"%cd%", !first_dir.empty() ? first_dir : cur_quoted);
    work = ReplaceCaseInsensitive(work, L"%c%",  cur_quoted);
    work = ReplaceCaseInsensitive(work, L"%d%",  first_dir);
    work = ReplaceCaseInsensitive(work, L"%f%",  L"");
    work = ReplaceCaseInsensitive(work, L"%s%",  first_dir);
    // Strip surrounding quotes from working dir if present
    if (work.size() >= 2 && work.front() == L'\"' && work.back() == L'\"') {
        work = work.substr(1, work.size() - 2);
    }
    cmd.working_dir = std::move(work);
    return cmd;
}

bool AppsManager::Execute(const UserApp& app, const AppExecContext& ctx, void* owner_hwnd) {
    if (app.IsFolder() || app.path.empty()) return false;
    ExpandedCommand cmd = ExpandVariables(app, ctx);
#ifdef _WIN32
    SHELLEXECUTEINFOW sei{};
    sei.cbSize       = sizeof(sei);
    sei.fMask        = SEE_MASK_DOENVSUBST | SEE_MASK_ASYNCOK | SEE_MASK_FLAG_LOG_USAGE;
    sei.hwnd         = reinterpret_cast<HWND>(owner_hwnd);
    sei.lpFile       = cmd.path.c_str();
    sei.lpParameters = cmd.args.empty() ? nullptr : cmd.args.c_str();
    sei.lpDirectory  = cmd.working_dir.empty() ? nullptr : cmd.working_dir.c_str();
    sei.nShow        = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
#else
    (void)cmd;
    (void)owner_hwnd;
    return true;
#endif
}

void AppsManager::LoadFromRegistry() {
    apps_.clear();
#ifdef _WIN32
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, reg::kApps, 0, KEY_READ, &hRoot) != ERROR_SUCCESS) {
        return;
    }
    for (int i = 0;; ++i) {
        std::wstring sub = std::to_wstring(i);
        HKEY hApp = nullptr;
        if (RegOpenKeyExW(hRoot, sub.c_str(), 0, KEY_READ, &hApp) != ERROR_SUCCESS) break;

        wchar_t buf[1024] = {};
        DWORD sz = sizeof(buf), type = 0;
        if (RegQueryValueExW(hApp, L"", nullptr, &type, reinterpret_cast<BYTE*>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ) {
            UserApp app;
            app.name = buf;

            DWORD children = 0;
            sz = sizeof(children);
            if (RegQueryValueExW(hApp, L"children", nullptr, &type, reinterpret_cast<BYTE*>(&children), &sz) == ERROR_SUCCESS &&
                type == REG_DWORD) {
                app.children_count = static_cast<int32_t>(children);
            } else {
                auto readStr = [&](const wchar_t* val_name, std::wstring& dst) {
                    DWORD bsz = sizeof(buf), btype = 0;
                    if (RegQueryValueExW(hApp, val_name, nullptr, &btype, reinterpret_cast<BYTE*>(buf), &bsz) == ERROR_SUCCESS &&
                        btype == REG_SZ) {
                        dst = buf;
                    }
                };
                readStr(L"path", app.path);
                readStr(L"args", app.args);
                readStr(L"wdir", app.working_dir);
                DWORD keyVal = 0;
                sz = sizeof(keyVal);
                if (RegQueryValueExW(hApp, L"key", nullptr, &type, reinterpret_cast<BYTE*>(&keyVal), &sz) == ERROR_SUCCESS &&
                    type == REG_DWORD) {
                    app.shortcut_key = static_cast<int32_t>(keyVal);
                }
            }
            apps_.push_back(std::move(app));
        }
        RegCloseKey(hApp);
    }
    RegCloseKey(hRoot);
#endif
}

void AppsManager::SaveToRegistry() const {
#ifdef _WIN32
    RegDeleteTreeW(HKEY_CURRENT_USER, reg::kApps);
    HKEY hRoot = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, reg::kApps, 0, nullptr, 0,
                        KEY_WRITE, nullptr, &hRoot, nullptr) != ERROR_SUCCESS) {
        return;
    }
    for (size_t i = 0; i < apps_.size(); ++i) {
        const auto& a = apps_[i];
        std::wstring sub = std::to_wstring(i);
        HKEY hApp = nullptr;
        if (RegCreateKeyExW(hRoot, sub.c_str(), 0, nullptr, 0,
                            KEY_WRITE, nullptr, &hApp, nullptr) == ERROR_SUCCESS) {
            auto writeStr = [&](const wchar_t* name, const std::wstring& val) {
                RegSetValueExW(hApp, name, 0, REG_SZ,
                               reinterpret_cast<const BYTE*>(val.c_str()),
                               static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
            };
            writeStr(L"", a.name);
            if (a.IsFolder()) {
                DWORD c = static_cast<DWORD>(a.children_count);
                RegSetValueExW(hApp, L"children", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&c), sizeof(c));
            } else {
                writeStr(L"path", a.path);
                writeStr(L"args", a.args);
                writeStr(L"wdir", a.working_dir);
                if (a.shortcut_key != 0) {
                    DWORD k = static_cast<DWORD>(a.shortcut_key);
                    RegSetValueExW(hApp, L"key", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&k), sizeof(k));
                }
            }
            RegCloseKey(hApp);
        }
    }
    RegCloseKey(hRoot);
#endif
}

} // namespace qt
