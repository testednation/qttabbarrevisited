// QTTabBar Native Configuration Implementation (Registry + Portable JSON)

#include "qt/qt_config.h"
#include "qt/qt_log.h"
#include "qt/qt_version.h"
#include <algorithm>
#include <cctype>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace qt {

namespace {

template <typename T>
T ClampVal(T v, T lo, T hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

// WinForms Keys modifier bits (kept exact for registry compatibility with classic QTTabBar).
constexpr int32_t kKeyShift   = 0x00010000;
constexpr int32_t kKeyControl = 0x00020000;
constexpr int32_t kKeyAlt     = 0x00040000;

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

bool ExtractJsonBool(const std::string& json, const std::string& key, bool& out) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (json.compare(pos, 4, "true") == 0) { out = true; return true; }
    if (json.compare(pos, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool ExtractJsonInt(const std::string& json, const std::string& key, int32_t& out) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    size_t end = pos;
    if (end < json.size() && (json[end] == '-' || json[end] == '+')) ++end;
    while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end]))) ++end;
    if (end == pos) return false;
    out = static_cast<int32_t>(std::strtol(json.substr(pos, end - pos).c_str(), nullptr, 10));
    return true;
}

bool ExtractJsonString(const std::string& json, const std::string& key, std::string& out) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = json.find('\"', pos + 1);
    if (pos == std::string::npos) return false;
    ++pos;
    std::string val;
    while (pos < json.size() && json[pos] != '\"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            ++pos;
            switch (json[pos]) {
                case '\"': val.push_back('\"'); break;
                case '\\': val.push_back('\\'); break;
                case 'n':  val.push_back('\n'); break;
                case 'r':  val.push_back('\r'); break;
                case 't':  val.push_back('\t'); break;
                default:   val.push_back(json[pos]); break;
            }
        } else {
            val.push_back(json[pos]);
        }
        ++pos;
    }
    out = std::move(val);
    return true;
}

} // namespace

void SkinConfig::SwitchNightMode(bool dark) {
    if (auto_color_change_close) return;
    if (dark) {
        toolbar_text_color      = ColorRGB::FromHex(0xF0F0F0);
        tab_text_active_color   = ColorRGB::FromHex(0xFFFFFF);
        tab_text_inactive_color = ColorRGB::FromHex(0xB8B8B8);
        tab_text_hot_color      = ColorRGB::FromHex(0x60CDFF);
        tab_shad_active_color   = ColorRGB::FromHex(0x1E1E1E);
        tab_shad_inactive_color = ColorRGB::FromHex(0x1E1E1E);
        tab_shad_hot_color      = ColorRGB::FromHex(0x1E1E1E);
        rebar_color             = ColorRGB::FromHex(0x202020);
        use_rebar_bg_color      = true;
    } else {
        toolbar_text_color      = ColorRGB::FromHex(0x1A1A1A);
        tab_text_active_color   = ColorRGB::FromHex(0x111111);
        tab_text_inactive_color = ColorRGB::FromHex(0x4A4A4A);
        tab_text_hot_color      = ColorRGB::FromHex(0x0067C0);
        tab_shad_active_color   = ColorRGB::FromHex(0xFFFFFF);
        tab_shad_inactive_color = ColorRGB::FromHex(0xFFFFFF);
        tab_shad_hot_color      = ColorRGB::FromHex(0xFFFFFF);
        rebar_color             = ColorRGB::FromHex(0xF3F3F3);
        use_rebar_bg_color      = true;
    }
}

BindAction MouseConfig::Lookup(MouseTarget target, MouseChord chord) const {
    const std::map<MouseChord, BindAction>* table = nullptr;
    switch (target) {
        case MouseTarget::Anywhere:           table = &global_actions; break;
        case MouseTarget::Tab:                table = &tab_actions;    break;
        case MouseTarget::TabBarBackground:   table = &bar_actions;    break;
        case MouseTarget::FolderLink:         table = &link_actions;   break;
        case MouseTarget::ExplorerItem:       table = &item_actions;   break;
        case MouseTarget::ExplorerBackground: table = &margin_actions; break;
    }
    if (!table) return BindAction::Nothing;
    auto it = table->find(chord);
    return (it != table->end()) ? it->second : BindAction::Nothing;
}

bool KeysConfig::LookupAction(int32_t key_combo, BindAction& out_action) const {
    int32_t target = key_combo | kFlagKeyEnabled;
    for (size_t i = 0; i < shortcuts.size(); ++i) {
        if (shortcuts[i] == target) {
            out_action = static_cast<BindAction>(i);
            return true;
        }
    }
    return false;
}

Config::Config() {
    // Default preview extensions
    tips.text_ext = {
        L".txt", L".log", L".md", L".markdown", L".ini", L".inf", L".cfg", L".conf",
        L".json", L".xml", L".yml", L".yaml", L".toml", L".csv", L".tsv",
        L".c", L".cpp", L".cc", L".h", L".hpp", L".cs", L".java", L".py", L".rb",
        L".js", L".ts", L".html", L".htm", L".css", L".sql", L".sh", L".bat", L".cmd",
        L".ps1", L".reg", L".rc", L".rs", L".go", L".cmake"
    };
    tips.image_ext = {
        L".png", L".jpg", L".jpeg", L".bmp", L".gif", L".ico", L".tif", L".tiff", L".webp"
    };
    tips.video_ext = {
        L".mp4", L".mkv", L".avi", L".mov", L".wmv", L".webm", L".m4v"
    };

    // Default ButtonBar layout
    bbar.button_indexes = {
        BII_NAVIGATION_BACK, BII_NAVIGATION_FWRD, BII_SEPARATOR,
        BII_GROUP, BII_RECENTTAB, BII_APPLICATIONLAUNCHER, BII_SEPARATOR,
        BII_NEWWINDOW, BII_CLONE, BII_LOCK, BII_MISCTOOL, BII_SEPARATOR,
        BII_CLOSE_CURRENT, BII_CLOSE_ALLBUTCURRENT, BII_REFRESH_SHELLBROWSER,
        BII_TOPMOST, BII_WINDOWOPACITY, BII_FILTERBAR, BII_OPTION
    };

    // Default Mouse chords (matching QTTabBar/Config.cs)
    mouse.global_actions = {
        {MouseChord::X1,                    BindAction::GoBack},
        {MouseChord::X2,                    BindAction::GoForward},
        {MouseChord::X1 | MouseChord::Ctrl, BindAction::GoFirst},
        {MouseChord::X2 | MouseChord::Ctrl, BindAction::GoLast},
    };
    mouse.tab_actions = {
        {MouseChord::Middle,                  BindAction::CloseTab},
        {MouseChord::Ctrl | MouseChord::Left, BindAction::LockTab},
        {MouseChord::Double,                  BindAction::UpOneLevelTab},
    };
    mouse.bar_actions = {
        {MouseChord::Double,                    BindAction::NewTab},
        {MouseChord::Middle,                    BindAction::RestoreLastClosed},
        {MouseChord::Ctrl | MouseChord::Middle, BindAction::TearOffCurrent},
    };
    mouse.link_actions = {
        {MouseChord::Middle,                    BindAction::ItemOpenInNewTab},
        {MouseChord::Ctrl | MouseChord::Middle, BindAction::ItemOpenInNewWindow},
    };
    mouse.item_actions = {
        {MouseChord::Middle,                    BindAction::ItemOpenInNewTab},
        {MouseChord::Ctrl | MouseChord::Middle, BindAction::ItemOpenInNewTabNoSel},
    };
    mouse.margin_actions = {
        {MouseChord::Double,                    BindAction::UpOneLevel},
        {MouseChord::Middle,                    BindAction::BrowseFolder},
        {MouseChord::Ctrl | MouseChord::Double, BindAction::OpenCmd},
        {MouseChord::Ctrl | MouseChord::Middle, BindAction::ItemsOpenInNewTabNoSel},
    };

    // Default Keyboard Shortcuts
    keys.shortcuts.assign(static_cast<size_t>(BindAction::KEYBOARD_ACTION_COUNT), 0);
    auto bindKey = [&](BindAction act, int32_t vk, int32_t mods) {
        size_t idx = static_cast<size_t>(act);
        if (idx < keys.shortcuts.size()) {
            keys.shortcuts[idx] = vk | mods | kFlagKeyEnabled;
        }
    };
    bindKey(BindAction::GoBack,              0x25 /*VK_LEFT*/,  kKeyAlt);
    bindKey(BindAction::GoForward,           0x27 /*VK_RIGHT*/, kKeyAlt);
    bindKey(BindAction::GoFirst,             0x25 /*VK_LEFT*/,  kKeyControl | kKeyAlt);
    bindKey(BindAction::GoLast,              0x27 /*VK_RIGHT*/, kKeyControl | kKeyAlt);
    bindKey(BindAction::NextTab,             0x09 /*VK_TAB*/,   kKeyControl);
    bindKey(BindAction::PreviousTab,         0x09 /*VK_TAB*/,   kKeyControl | kKeyShift);
    bindKey(BindAction::NewTab,              'T',               kKeyControl);
    bindKey(BindAction::NewWindow,           'T',               kKeyControl | kKeyShift);
    bindKey(BindAction::CloseCurrent,        'W',               kKeyControl);
    bindKey(BindAction::CloseAllButCurrent,  'W',               kKeyControl | kKeyShift);
    bindKey(BindAction::RestoreLastClosed,   'Z',               kKeyControl | kKeyShift);
    bindKey(BindAction::BrowseFolder,        'O',               kKeyControl);
    bindKey(BindAction::ShowOptions,         'O',               kKeyAlt);
    bindKey(BindAction::ShowToolbarMenu,     0xBC /*OEM_COMMA*/,kKeyAlt);
    bindKey(BindAction::ShowTabMenuCurrent,  0xBE /*OEM_PERIOD*/,kKeyAlt);
    bindKey(BindAction::ShowGroupMenu,       'G',               kKeyAlt);
    bindKey(BindAction::ShowUserAppsMenu,    'H',               kKeyAlt);
    bindKey(BindAction::ShowRecentTabsMenu,  'U',               kKeyAlt);
    bindKey(BindAction::ShowRecentFilesMenu, 'F',               kKeyAlt);
    bindKey(BindAction::NewFile,             'N',               kKeyControl | kKeyAlt);
    bindKey(BindAction::CreateNewGroup,      'D',               kKeyControl);
}

void Config::Validate() {
    tips.preview_max_width  = ClampVal(tips.preview_max_width, 128, 1920);
    tips.preview_max_height = ClampVal(tips.preview_max_height, 96, 1200);
    misc.tab_history_count  = ClampVal(misc.tab_history_count, 1, 50);
    misc.file_history_count = ClampVal(misc.file_history_count, 1, 50);
    misc.network_timeout    = ClampVal(misc.network_timeout, 0, 120);
    skin.tab_height         = ClampVal(skin.tab_height, 16, 56);
    skin.tab_min_width      = ClampVal(skin.tab_min_width, 32, 240);
    skin.tab_max_width      = ClampVal(skin.tab_max_width, 60, 999);
    if (skin.tab_max_width < skin.tab_min_width) {
        skin.tab_max_width = skin.tab_min_width;
    }
    skin.overlap_pixels     = ClampVal(skin.overlap_pixels, 0, 20);
    if (keys.shortcuts.size() < static_cast<size_t>(BindAction::KEYBOARD_ACTION_COUNT)) {
        keys.shortcuts.resize(static_cast<size_t>(BindAction::KEYBOARD_ACTION_COUNT), 0);
    }
}

std::string SerializeConfigJson(const Config& cfg) {
    std::ostringstream ss;
    ss << "{\n";
    ss << "  \"version\": \"" << QTTABBAR_VERSION_STR << "\",\n";
    ss << "  \"CaptureNewWindows\": " << (cfg.window.capture_new_windows ? "true" : "false") << ",\n";
    ss << "  \"RestoreSession\": " << (cfg.window.restore_session ? "true" : "false") << ",\n";
    ss << "  \"RestoreOnlyLocked\": " << (cfg.window.restore_only_locked ? "true" : "false") << ",\n";
    ss << "  \"AutoEnableExperimental\": " << (cfg.window.auto_enable_experimental ? "true" : "false") << ",\n";
    ss << "  \"TrayOnClose\": " << (cfg.window.tray_on_close ? "true" : "false") << ",\n";
    ss << "  \"TrayOnMinimize\": " << (cfg.window.tray_on_minimize ? "true" : "false") << ",\n";
    ss << "  \"DefaultLocation\": \"" << JsonEscape(WideToUtf8(cfg.window.default_location)) << "\",\n";
    ss << "  \"NewTabPosition\": " << static_cast<int32_t>(cfg.tabs.new_tab_position) << ",\n";
    ss << "  \"NextAfterClosed\": " << static_cast<int32_t>(cfg.tabs.next_after_closed) << ",\n";
    ss << "  \"ActivateNewTab\": " << (cfg.tabs.activate_new_tab ? "true" : "false") << ",\n";
    ss << "  \"NeverOpenSame\": " << (cfg.tabs.never_open_same ? "true" : "false") << ",\n";
    ss << "  \"RenameAmbTabs\": " << (cfg.tabs.rename_ambiguous_tabs ? "true" : "false") << ",\n";
    ss << "  \"ShowFolderIcon\": " << (cfg.tabs.show_folder_icon ? "true" : "false") << ",\n";
    ss << "  \"ShowCloseButtons\": " << (cfg.tabs.show_close_buttons ? "true" : "false") << ",\n";
    ss << "  \"MultipleTabRows\": " << (cfg.tabs.multiple_tab_rows ? "true" : "false") << ",\n";
    ss << "  \"NeedPlusButton\": " << (cfg.tabs.need_plus_button ? "true" : "false") << ",\n";
    ss << "  \"BackspaceUpLevel\": " << (cfg.tweaks.backspace_up_level ? "true" : "false") << ",\n";
    ss << "  \"HorizontalScroll\": " << (cfg.tweaks.horizontal_scroll ? "true" : "false") << ",\n";
    ss << "  \"KillExtWhileRenaming\": " << (cfg.tweaks.kill_ext_while_renaming ? "true" : "false") << ",\n";
    ss << "  \"AlternateRowColors\": " << (cfg.tweaks.alternate_row_colors ? "true" : "false") << ",\n";
    ss << "  \"ShowSubDirTips\": " << (cfg.tips.show_subdir_tips ? "true" : "false") << ",\n";
    ss << "  \"ShowTooltipPreviews\": " << (cfg.tips.show_tooltip_previews ? "true" : "false") << ",\n";
    ss << "  \"ShowPreviewsWithShift\": " << (cfg.tips.show_previews_with_shift ? "true" : "false") << ",\n";
    ss << "  \"PreviewMaxWidth\": " << cfg.tips.preview_max_width << ",\n";
    ss << "  \"PreviewMaxHeight\": " << cfg.tips.preview_max_height << ",\n";
    ss << "  \"TabHistoryCount\": " << cfg.misc.tab_history_count << ",\n";
    ss << "  \"FileHistoryCount\": " << cfg.misc.file_history_count << ",\n";
    ss << "  \"EnableLog\": " << (cfg.misc.enable_log ? "true" : "false") << ",\n";
    ss << "  \"TabHeight\": " << cfg.skin.tab_height << ",\n";
    ss << "  \"TabMinWidth\": " << cfg.skin.tab_min_width << ",\n";
    ss << "  \"TabMaxWidth\": " << cfg.skin.tab_max_width << ",\n";
    ss << "  \"ActiveTabInBold\": " << (cfg.skin.active_tab_in_bold ? "true" : "false") << ",\n";
    ss << "  \"LargeButtons\": " << (cfg.bbar.large_buttons ? "true" : "false") << ",\n";
    ss << "  \"ShowButtonLabels\": " << (cfg.bbar.show_button_labels ? "true" : "false") << ",\n";
    ss << "  \"UseTabSwitcher\": " << (cfg.keys.use_tab_switcher ? "true" : "false") << ",\n";
    ss << "  \"LangFile\": \"" << JsonEscape(WideToUtf8(cfg.lang.lang_file)) << "\"\n";
    ss << "}\n";
    return ss.str();
}

bool DeserializeConfigJson(const std::string& json, Config& out_cfg) {
    if (json.find('{') == std::string::npos) return false;
    ExtractJsonBool(json, "CaptureNewWindows", out_cfg.window.capture_new_windows);
    ExtractJsonBool(json, "RestoreSession", out_cfg.window.restore_session);
    ExtractJsonBool(json, "RestoreOnlyLocked", out_cfg.window.restore_only_locked);
    ExtractJsonBool(json, "AutoEnableExperimental", out_cfg.window.auto_enable_experimental);
    ExtractJsonBool(json, "TrayOnClose", out_cfg.window.tray_on_close);
    ExtractJsonBool(json, "TrayOnMinimize", out_cfg.window.tray_on_minimize);

    std::string s;
    if (ExtractJsonString(json, "DefaultLocation", s)) {
        out_cfg.window.default_location = Utf8ToWide(s);
    }
    int32_t v = 0;
    if (ExtractJsonInt(json, "NewTabPosition", v)) out_cfg.tabs.new_tab_position = static_cast<TabPos>(v);
    if (ExtractJsonInt(json, "NextAfterClosed", v)) out_cfg.tabs.next_after_closed = static_cast<TabPos>(v);
    ExtractJsonBool(json, "ActivateNewTab", out_cfg.tabs.activate_new_tab);
    ExtractJsonBool(json, "NeverOpenSame", out_cfg.tabs.never_open_same);
    ExtractJsonBool(json, "RenameAmbTabs", out_cfg.tabs.rename_ambiguous_tabs);
    ExtractJsonBool(json, "ShowFolderIcon", out_cfg.tabs.show_folder_icon);
    ExtractJsonBool(json, "ShowCloseButtons", out_cfg.tabs.show_close_buttons);
    ExtractJsonBool(json, "MultipleTabRows", out_cfg.tabs.multiple_tab_rows);
    ExtractJsonBool(json, "NeedPlusButton", out_cfg.tabs.need_plus_button);

    ExtractJsonBool(json, "BackspaceUpLevel", out_cfg.tweaks.backspace_up_level);
    ExtractJsonBool(json, "HorizontalScroll", out_cfg.tweaks.horizontal_scroll);
    ExtractJsonBool(json, "KillExtWhileRenaming", out_cfg.tweaks.kill_ext_while_renaming);
    ExtractJsonBool(json, "AlternateRowColors", out_cfg.tweaks.alternate_row_colors);

    ExtractJsonBool(json, "ShowSubDirTips", out_cfg.tips.show_subdir_tips);
    ExtractJsonBool(json, "ShowTooltipPreviews", out_cfg.tips.show_tooltip_previews);
    ExtractJsonBool(json, "ShowPreviewsWithShift", out_cfg.tips.show_previews_with_shift);
    ExtractJsonInt(json, "PreviewMaxWidth", out_cfg.tips.preview_max_width);
    ExtractJsonInt(json, "PreviewMaxHeight", out_cfg.tips.preview_max_height);

    ExtractJsonInt(json, "TabHistoryCount", out_cfg.misc.tab_history_count);
    ExtractJsonInt(json, "FileHistoryCount", out_cfg.misc.file_history_count);
    ExtractJsonBool(json, "EnableLog", out_cfg.misc.enable_log);

    ExtractJsonInt(json, "TabHeight", out_cfg.skin.tab_height);
    ExtractJsonInt(json, "TabMinWidth", out_cfg.skin.tab_min_width);
    ExtractJsonInt(json, "TabMaxWidth", out_cfg.skin.tab_max_width);
    ExtractJsonBool(json, "ActiveTabInBold", out_cfg.skin.active_tab_in_bold);

    ExtractJsonBool(json, "LargeButtons", out_cfg.bbar.large_buttons);
    ExtractJsonBool(json, "ShowButtonLabels", out_cfg.bbar.show_button_labels);
    ExtractJsonBool(json, "UseTabSwitcher", out_cfg.keys.use_tab_switcher);
    if (ExtractJsonString(json, "LangFile", s)) {
        out_cfg.lang.lang_file = Utf8ToWide(s);
    }

    out_cfg.Validate();
    return true;
}

#ifdef _WIN32
namespace {
void RegReadBool(HKEY hKey, const wchar_t* name, bool& val) {
    DWORD d = 0, sz = sizeof(d), type = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&d), &sz) == ERROR_SUCCESS && type == REG_DWORD) {
        val = (d != 0);
    }
}
void RegReadInt(HKEY hKey, const wchar_t* name, int32_t& val) {
    DWORD d = 0, sz = sizeof(d), type = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&d), &sz) == ERROR_SUCCESS && type == REG_DWORD) {
        val = static_cast<int32_t>(d);
    }
}
void RegReadStr(HKEY hKey, const wchar_t* name, std::wstring& val) {
    DWORD sz = 0, type = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && sz >= sizeof(wchar_t)) {
        std::wstring buf(sz / sizeof(wchar_t), L'\0');
        if (RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&buf[0]), &sz) == ERROR_SUCCESS) {
            while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
            val = std::move(buf);
        }
    }
}
void RegWriteBool(HKEY hKey, const wchar_t* name, bool val) {
    DWORD d = val ? 1u : 0u;
    RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&d), sizeof(d));
}
void RegWriteInt(HKEY hKey, const wchar_t* name, int32_t val) {
    DWORD d = static_cast<DWORD>(val);
    RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&d), sizeof(d));
}
void RegWriteStr(HKEY hKey, const wchar_t* name, const std::wstring& val) {
    RegSetValueExW(hKey, name, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(val.c_str()),
                   static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
}
} // namespace
#endif

bool LoadConfigFromRegistry(Config& cfg) {
#ifdef _WIN32
    auto openSub = [](const wchar_t* cat) -> HKEY {
        std::wstring path = std::wstring(reg::kConfig) + cat;
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return nullptr;
        return k;
    };
    if (HKEY k = openSub(L"Window")) {
        RegReadBool(k, L"CaptureNewWindows", cfg.window.capture_new_windows);
        RegReadBool(k, L"CaptureWeChatSelection", cfg.window.capture_wechat_selection);
        RegReadBool(k, L"RestoreSession", cfg.window.restore_session);
        RegReadBool(k, L"RestoreOnlyLocked", cfg.window.restore_only_locked);
        RegReadBool(k, L"CloseBtnClosesUnlocked", cfg.window.close_btn_closes_unlocked);
        RegReadBool(k, L"CloseBtnClosesSingleTab", cfg.window.close_btn_closes_single_tab);
        RegReadBool(k, L"TrayOnClose", cfg.window.tray_on_close);
        RegReadBool(k, L"TrayOnMinimize", cfg.window.tray_on_minimize);
        RegReadBool(k, L"AutoEnableExperimental", cfg.window.auto_enable_experimental);
        RegReadBool(k, L"OpenExplorerMaximized", cfg.window.open_explorer_maximized);
        RegReadStr(k, L"DefaultLocationPath", cfg.window.default_location);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Tabs")) {
        int32_t v = 0;
        RegReadInt(k, L"NewTabPosition", v); cfg.tabs.new_tab_position = static_cast<TabPos>(v);
        v = static_cast<int32_t>(cfg.tabs.next_after_closed);
        RegReadInt(k, L"NextAfterClosed", v); cfg.tabs.next_after_closed = static_cast<TabPos>(v);
        RegReadBool(k, L"ActivateNewTab", cfg.tabs.activate_new_tab);
        RegReadBool(k, L"NeverOpenSame", cfg.tabs.never_open_same);
        RegReadBool(k, L"RenameAmbTabs", cfg.tabs.rename_ambiguous_tabs);
        RegReadBool(k, L"ShowFolderIcon", cfg.tabs.show_folder_icon);
        RegReadBool(k, L"ShowSubDirTipOnTab", cfg.tabs.show_subdir_tip_on_tab);
        RegReadBool(k, L"ShowDriveLetters", cfg.tabs.show_drive_letters);
        RegReadBool(k, L"ShowCloseButtons", cfg.tabs.show_close_buttons);
        RegReadBool(k, L"CloseBtnsWithAlt", cfg.tabs.close_btns_with_alt);
        RegReadBool(k, L"CloseBtnsOnHover", cfg.tabs.close_btns_on_hover);
        RegReadBool(k, L"ShowNavButtons", cfg.tabs.show_nav_buttons);
        RegReadBool(k, L"MultipleTabRows", cfg.tabs.multiple_tab_rows);
        RegReadBool(k, L"NeedPlusButton", cfg.tabs.need_plus_button);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Tweaks")) {
        RegReadBool(k, L"AlwaysShowHeaders", cfg.tweaks.always_show_headers);
        RegReadBool(k, L"KillExtWhileRenaming", cfg.tweaks.kill_ext_while_renaming);
        RegReadBool(k, L"WrapArrowKeySelection", cfg.tweaks.wrap_arrow_key_selection);
        RegReadBool(k, L"BackspaceUpLevel", cfg.tweaks.backspace_up_level);
        RegReadBool(k, L"HorizontalScroll", cfg.tweaks.horizontal_scroll);
        RegReadBool(k, L"DetailsGridLines", cfg.tweaks.details_grid_lines);
        RegReadBool(k, L"AlternateRowColors", cfg.tweaks.alternate_row_colors);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Tips")) {
        RegReadBool(k, L"ShowSubDirTips", cfg.tips.show_subdir_tips);
        RegReadBool(k, L"SubDirTipsPreview", cfg.tips.subdir_tips_preview);
        RegReadBool(k, L"SubDirTipsFiles", cfg.tips.subdir_tips_files);
        RegReadBool(k, L"SubDirTipsWithShift", cfg.tips.subdir_tips_with_shift);
        RegReadBool(k, L"ShowTooltipPreviews", cfg.tips.show_tooltip_previews);
        RegReadBool(k, L"ShowPreviewsWithShift", cfg.tips.show_previews_with_shift);
        RegReadBool(k, L"ShowPreviewInfo", cfg.tips.show_preview_info);
        RegReadInt(k, L"PreviewMaxWidth", cfg.tips.preview_max_width);
        RegReadInt(k, L"PreviewMaxHeight", cfg.tips.preview_max_height);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Misc")) {
        RegReadBool(k, L"KeepHistory", cfg.misc.keep_history);
        RegReadInt(k, L"TabHistoryCount", cfg.misc.tab_history_count);
        RegReadBool(k, L"KeepRecentFiles", cfg.misc.keep_recent_files);
        RegReadInt(k, L"FileHistoryCount", cfg.misc.file_history_count);
        RegReadInt(k, L"NetworkTimeout", cfg.misc.network_timeout);
        RegReadBool(k, L"EnableLog", cfg.misc.enable_log);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Skin")) {
        RegReadInt(k, L"TabHeight", cfg.skin.tab_height);
        RegReadInt(k, L"TabMinWidth", cfg.skin.tab_min_width);
        RegReadInt(k, L"TabMaxWidth", cfg.skin.tab_max_width);
        RegReadBool(k, L"FixedWidthTabs", cfg.skin.fixed_width_tabs);
        RegReadBool(k, L"TabTextCentered", cfg.skin.tab_text_centered);
        RegReadBool(k, L"ActiveTabInBold", cfg.skin.active_tab_in_bold);
        RegReadBool(k, L"UseRebarBGColor", cfg.skin.use_rebar_bg_color);
        RegReadBool(k, L"UseTabSkin", cfg.skin.use_tab_skin);
        RegReadStr(k, L"TabImageFile", cfg.skin.tab_image_file);
        RegReadStr(k, L"RebarImageFile", cfg.skin.rebar_image_file);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"BBar")) {
        RegReadBool(k, L"LargeButtons", cfg.bbar.large_buttons);
        RegReadBool(k, L"LockSearchBarWidth", cfg.bbar.lock_search_bar_width);
        RegReadBool(k, L"LockDropDownButtons", cfg.bbar.lock_dropdown_buttons);
        RegReadBool(k, L"ShowButtonLabels", cfg.bbar.show_button_labels);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Keys")) {
        RegReadBool(k, L"UseTabSwitcher", cfg.keys.use_tab_switcher);
        RegCloseKey(k);
    }
    if (HKEY k = openSub(L"Lang")) {
        RegReadBool(k, L"UseLangFile", cfg.lang.use_lang_file);
        RegReadStr(k, L"LangFile", cfg.lang.lang_file);
        RegReadStr(k, L"BuiltInLang", cfg.lang.built_in_lang);
        RegReadInt(k, L"BuiltInLangSelectedIndex", cfg.lang.built_in_lang_index);
        RegCloseKey(k);
    }
    cfg.Validate();
    return true;
#else
    (void)cfg;
    return false;
#endif
}

bool SaveConfigToRegistry(const Config& cfg) {
#ifdef _WIN32
    auto createSub = [](const wchar_t* cat) -> HKEY {
        std::wstring path = std::wstring(reg::kConfig) + cat;
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0,
                            KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return nullptr;
        return k;
    };
    if (HKEY k = createSub(L"Window")) {
        RegWriteBool(k, L"CaptureNewWindows", cfg.window.capture_new_windows);
        RegWriteBool(k, L"CaptureWeChatSelection", cfg.window.capture_wechat_selection);
        RegWriteBool(k, L"RestoreSession", cfg.window.restore_session);
        RegWriteBool(k, L"RestoreOnlyLocked", cfg.window.restore_only_locked);
        RegWriteBool(k, L"CloseBtnClosesUnlocked", cfg.window.close_btn_closes_unlocked);
        RegWriteBool(k, L"CloseBtnClosesSingleTab", cfg.window.close_btn_closes_single_tab);
        RegWriteBool(k, L"TrayOnClose", cfg.window.tray_on_close);
        RegWriteBool(k, L"TrayOnMinimize", cfg.window.tray_on_minimize);
        RegWriteBool(k, L"AutoEnableExperimental", cfg.window.auto_enable_experimental);
        RegWriteBool(k, L"OpenExplorerMaximized", cfg.window.open_explorer_maximized);
        RegWriteStr(k, L"DefaultLocationPath", cfg.window.default_location);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Tabs")) {
        RegWriteInt(k, L"NewTabPosition", static_cast<int32_t>(cfg.tabs.new_tab_position));
        RegWriteInt(k, L"NextAfterClosed", static_cast<int32_t>(cfg.tabs.next_after_closed));
        RegWriteBool(k, L"ActivateNewTab", cfg.tabs.activate_new_tab);
        RegWriteBool(k, L"NeverOpenSame", cfg.tabs.never_open_same);
        RegWriteBool(k, L"RenameAmbTabs", cfg.tabs.rename_ambiguous_tabs);
        RegWriteBool(k, L"ShowFolderIcon", cfg.tabs.show_folder_icon);
        RegWriteBool(k, L"ShowSubDirTipOnTab", cfg.tabs.show_subdir_tip_on_tab);
        RegWriteBool(k, L"ShowDriveLetters", cfg.tabs.show_drive_letters);
        RegWriteBool(k, L"ShowCloseButtons", cfg.tabs.show_close_buttons);
        RegWriteBool(k, L"CloseBtnsWithAlt", cfg.tabs.close_btns_with_alt);
        RegWriteBool(k, L"CloseBtnsOnHover", cfg.tabs.close_btns_on_hover);
        RegWriteBool(k, L"ShowNavButtons", cfg.tabs.show_nav_buttons);
        RegWriteBool(k, L"MultipleTabRows", cfg.tabs.multiple_tab_rows);
        RegWriteBool(k, L"NeedPlusButton", cfg.tabs.need_plus_button);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Tweaks")) {
        RegWriteBool(k, L"AlwaysShowHeaders", cfg.tweaks.always_show_headers);
        RegWriteBool(k, L"KillExtWhileRenaming", cfg.tweaks.kill_ext_while_renaming);
        RegWriteBool(k, L"WrapArrowKeySelection", cfg.tweaks.wrap_arrow_key_selection);
        RegWriteBool(k, L"BackspaceUpLevel", cfg.tweaks.backspace_up_level);
        RegWriteBool(k, L"HorizontalScroll", cfg.tweaks.horizontal_scroll);
        RegWriteBool(k, L"DetailsGridLines", cfg.tweaks.details_grid_lines);
        RegWriteBool(k, L"AlternateRowColors", cfg.tweaks.alternate_row_colors);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Tips")) {
        RegWriteBool(k, L"ShowSubDirTips", cfg.tips.show_subdir_tips);
        RegWriteBool(k, L"SubDirTipsPreview", cfg.tips.subdir_tips_preview);
        RegWriteBool(k, L"SubDirTipsFiles", cfg.tips.subdir_tips_files);
        RegWriteBool(k, L"SubDirTipsWithShift", cfg.tips.subdir_tips_with_shift);
        RegWriteBool(k, L"ShowTooltipPreviews", cfg.tips.show_tooltip_previews);
        RegWriteBool(k, L"ShowPreviewsWithShift", cfg.tips.show_previews_with_shift);
        RegWriteBool(k, L"ShowPreviewInfo", cfg.tips.show_preview_info);
        RegWriteInt(k, L"PreviewMaxWidth", cfg.tips.preview_max_width);
        RegWriteInt(k, L"PreviewMaxHeight", cfg.tips.preview_max_height);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Misc")) {
        RegWriteBool(k, L"KeepHistory", cfg.misc.keep_history);
        RegWriteInt(k, L"TabHistoryCount", cfg.misc.tab_history_count);
        RegWriteBool(k, L"KeepRecentFiles", cfg.misc.keep_recent_files);
        RegWriteInt(k, L"FileHistoryCount", cfg.misc.file_history_count);
        RegWriteInt(k, L"NetworkTimeout", cfg.misc.network_timeout);
        RegWriteBool(k, L"EnableLog", cfg.misc.enable_log);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Skin")) {
        RegWriteInt(k, L"TabHeight", cfg.skin.tab_height);
        RegWriteInt(k, L"TabMinWidth", cfg.skin.tab_min_width);
        RegWriteInt(k, L"TabMaxWidth", cfg.skin.tab_max_width);
        RegWriteBool(k, L"FixedWidthTabs", cfg.skin.fixed_width_tabs);
        RegWriteBool(k, L"TabTextCentered", cfg.skin.tab_text_centered);
        RegWriteBool(k, L"ActiveTabInBold", cfg.skin.active_tab_in_bold);
        RegWriteBool(k, L"UseRebarBGColor", cfg.skin.use_rebar_bg_color);
        RegWriteBool(k, L"UseTabSkin", cfg.skin.use_tab_skin);
        RegWriteStr(k, L"TabImageFile", cfg.skin.tab_image_file);
        RegWriteStr(k, L"RebarImageFile", cfg.skin.rebar_image_file);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"BBar")) {
        RegWriteBool(k, L"LargeButtons", cfg.bbar.large_buttons);
        RegWriteBool(k, L"LockSearchBarWidth", cfg.bbar.lock_search_bar_width);
        RegWriteBool(k, L"LockDropDownButtons", cfg.bbar.lock_dropdown_buttons);
        RegWriteBool(k, L"ShowButtonLabels", cfg.bbar.show_button_labels);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Keys")) {
        RegWriteBool(k, L"UseTabSwitcher", cfg.keys.use_tab_switcher);
        RegCloseKey(k);
    }
    if (HKEY k = createSub(L"Lang")) {
        RegWriteBool(k, L"UseLangFile", cfg.lang.use_lang_file);
        RegWriteStr(k, L"LangFile", cfg.lang.lang_file);
        RegWriteStr(k, L"BuiltInLang", cfg.lang.built_in_lang);
        RegWriteInt(k, L"BuiltInLangSelectedIndex", cfg.lang.built_in_lang_index);
        RegCloseKey(k);
    }
    return true;
#else
    (void)cfg;
    return false;
#endif
}

static Config g_config;

Config& GetConfig() {
    return g_config;
}

void SetConfig(const Config& cfg) {
    g_config = cfg;
    g_config.Validate();
}

} // namespace qt
