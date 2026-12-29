// QTTabBar Native C/C++ Configuration Schema & Persistence
// Mirrors all 12 QTTabBar Config categories with HKCU Registry & portable JSON I/O.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "qt_enums.h"

namespace qt {

struct ColorRGB {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    uint32_t ToColorRef() const {
        return static_cast<uint32_t>(r) |
               (static_cast<uint32_t>(g) << 8) |
               (static_cast<uint32_t>(b) << 16);
    }
    uint32_t ToARGB() const {
        return (static_cast<uint32_t>(a) << 24) |
               (static_cast<uint32_t>(r) << 16) |
               (static_cast<uint32_t>(g) << 8) |
               static_cast<uint32_t>(b);
    }
    static ColorRGB FromRGB(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255) {
        return ColorRGB{r_, g_, b_, a_};
    }
    static ColorRGB FromHex(uint32_t rgb) {
        return ColorRGB{
            static_cast<uint8_t>((rgb >> 16) & 0xFF),
            static_cast<uint8_t>((rgb >> 8) & 0xFF),
            static_cast<uint8_t>(rgb & 0xFF),
            255
        };
    }
    bool operator==(const ColorRGB& o) const {
        return r == o.r && g == o.g && b == o.b && a == o.a;
    }
};

struct Padding {
    int32_t left   = 0;
    int32_t top    = 0;
    int32_t right  = 0;
    int32_t bottom = 0;
};

struct FontSpec {
    std::wstring name  = L"Segoe UI";
    float        size  = 9.0f;
    bool         bold  = false;
    bool         italic= false;
};

struct WindowConfig {
    bool capture_new_windows        = true;
    bool capture_wechat_selection   = false;
    bool restore_session            = true;
    bool restore_only_locked        = false;
    bool close_btn_closes_unlocked  = false;
    bool close_btn_closes_single_tab= true;
    bool tray_on_close              = false;
    bool tray_on_minimize           = false;
    bool auto_hook_window           = false;
    bool show_fail_nav_msg          = false;
    bool auto_enable_experimental   = true;   // Win11 auto-attach via BHO
    bool open_explorer_maximized    = false;
    std::wstring default_location   = L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"; // This PC
};

struct TabsConfig {
    TabPos new_tab_position         = TabPos::Rightmost;
    TabPos next_after_closed        = TabPos::LastActive;
    bool   activate_new_tab         = true;
    bool   never_open_same          = true;
    bool   rename_ambiguous_tabs    = true;
    bool   drag_over_tab_opens_sdt  = true;
    bool   show_folder_icon         = true;
    bool   show_subdir_tip_on_tab   = false;
    bool   show_drive_letters       = false;
    bool   show_close_buttons       = true;
    bool   close_btns_with_alt      = false;
    bool   close_btns_on_hover      = false;
    bool   show_nav_buttons         = false;
    bool   nav_buttons_on_right     = true;
    bool   multiple_tab_rows        = true;
    bool   active_tab_on_bottom_row = false;
    bool   need_plus_button         = true;
};

struct TweaksConfig {
    bool     always_show_headers      = false;
    bool     kill_ext_while_renaming  = true;
    bool     redirect_library_folders = false;
    bool     f2_selection             = false;
    bool     wrap_arrow_key_selection = true;
    bool     backspace_up_level       = true;
    bool     horizontal_scroll        = true;
    bool     force_sys_list_view      = false;
    bool     toggle_full_row_select   = false;
    bool     details_grid_lines       = false;
    bool     alternate_row_colors     = false;
    ColorRGB alt_row_bg_color         = ColorRGB::FromHex(0xFAF5F1);
    ColorRGB alt_row_fg_color         = ColorRGB::FromHex(0x1E1E1E);
};

struct TipsConfig {
    bool     show_subdir_tips         = true;
    bool     subdir_tips_preview      = true;
    bool     subdir_tips_files        = true;
    bool     subdir_tips_with_shift   = false;
    bool     show_tooltip_previews    = true;
    bool     show_previews_with_shift = true;
    bool     show_preview_info        = true;
    int32_t  preview_max_width        = 600;
    int32_t  preview_max_height       = 400;
    FontSpec preview_font             = {L"Segoe UI", 9.0f, false, false};
    std::vector<std::wstring> text_ext;
    std::vector<std::wstring> image_ext;
    std::vector<std::wstring> video_ext;
};

struct MiscConfig {
    bool    taskbar_thumbnails = false;
    bool    keep_history       = true;
    int32_t tab_history_count  = 15;
    bool    keep_recent_files  = true;
    int32_t file_history_count = 15;
    int32_t network_timeout    = 0;
    bool    auto_update        = false;
    bool    sound_box          = false;
    bool    enable_log         = false;
};

struct SkinConfig {
    bool        use_tab_skin            = false;
    std::wstring tab_image_file;
    Padding     tab_size_margin;
    Padding     tab_content_margin;
    int32_t     overlap_pixels          = 0;
    bool        hit_test_transparent    = false;
    int32_t     tab_height              = 30;
    int32_t     tab_min_width           = 100;
    int32_t     tab_max_width           = 200;
    bool        fixed_width_tabs        = false;
    FontSpec    tab_text_font           = {L"Segoe UI", 9.0f, false, false};
    ColorRGB    toolbar_text_color      = ColorRGB::FromHex(0x1A1A1A);
    ColorRGB    tab_text_active_color   = ColorRGB::FromHex(0x111111);
    ColorRGB    tab_text_inactive_color = ColorRGB::FromHex(0x444444);
    ColorRGB    tab_text_hot_color      = ColorRGB::FromHex(0x0067C0);
    ColorRGB    tab_shad_active_color   = ColorRGB::FromHex(0xF5F5F5);
    ColorRGB    tab_shad_inactive_color = ColorRGB::FromHex(0xF5F5F5);
    ColorRGB    tab_shad_hot_color      = ColorRGB::FromHex(0xF5F5F5);
    bool        tab_title_shadows       = false;
    bool        tab_text_centered       = false;
    bool        use_rebar_bg_color      = true;
    ColorRGB    rebar_color             = ColorRGB::FromHex(0xF3F3F3);
    bool        use_rebar_image         = false;
    StretchMode rebar_stretch_mode      = StretchMode::Tile;
    std::wstring rebar_image_file;
    bool        rebar_image_separate    = false;
    Padding     rebar_size_margin;
    bool        active_tab_in_bold      = true;
    bool        auto_color_change_close = false;
    bool        draw_horiz_bg_color     = false;
    bool        draw_vert_bg_color      = false;

    void SwitchNightMode(bool dark);
};

struct BBarConfig {
    std::vector<int32_t>      button_indexes;
    std::vector<std::wstring> active_plugin_ids;
    bool                      large_buttons          = true;
    bool                      lock_search_bar_width  = true;
    bool                      lock_dropdown_buttons  = true;
    bool                      show_button_labels     = true;
    std::wstring              image_strip_path;
};

struct MouseConfig {
    bool mouse_scrolls_hot_wnd = false;
    std::map<MouseChord, BindAction> global_actions;
    std::map<MouseChord, BindAction> tab_actions;
    std::map<MouseChord, BindAction> bar_actions;
    std::map<MouseChord, BindAction> link_actions;
    std::map<MouseChord, BindAction> item_actions;
    std::map<MouseChord, BindAction> margin_actions;

    BindAction Lookup(MouseTarget target, MouseChord chord) const;
};

struct KeysConfig {
    std::vector<int32_t> shortcuts; // indexed by BindAction [0..KEYBOARD_ACTION_COUNT)
    std::map<std::wstring, std::vector<int32_t>> plugin_shortcuts;
    bool use_tab_switcher = true;

    bool LookupAction(int32_t key_combo, BindAction& out_action) const;
};

struct PluginConfig {
    std::vector<std::wstring> enabled;
};

struct LangConfig {
    std::vector<std::wstring> plugin_lang_files;
    bool         use_lang_file       = false;
    std::wstring lang_file;
    std::wstring built_in_lang       = L"English";
    int32_t      built_in_lang_index = 0;
};

struct DesktopConfig {
    int32_t first_item              = 0;
    int32_t second_item             = 1;
    int32_t third_item              = 2;
    int32_t fourth_item             = 3;
    bool    group_expanded          = false;
    bool    recent_tab_expanded     = false;
    bool    application_expanded    = false;
    bool    recent_file_expanded    = false;
    bool    taskbar_dblclick_enabled= true;
    bool    desktop_dblclick_enabled= true;
    bool    lock_menu               = false;
    bool    title_background        = false;
    bool    include_group           = true;
    bool    include_recent_tab      = true;
    bool    include_application     = true;
    bool    include_recent_file     = true;
    bool    one_click_menu          = false;
    bool    enable_app_shortcuts    = true;
    int32_t width                   = 12;
    int32_t last_selected_index     = 0;
};

struct Config {
    WindowConfig  window;
    TabsConfig    tabs;
    TweaksConfig  tweaks;
    TipsConfig    tips;
    MiscConfig    misc;
    SkinConfig    skin;
    BBarConfig    bbar;
    MouseConfig   mouse;
    KeysConfig    keys;
    PluginConfig  plugin;
    LangConfig    lang;
    DesktopConfig desktop;

    Config();
    void Validate();
};

// Portable JSON serialization (works on Linux & Windows for backup/import/tests).
std::string SerializeConfigJson(const Config& cfg);
bool DeserializeConfigJson(const std::string& json, Config& out_cfg);

// Windows Registry persistence (HKCU\Software\QTTabBar\Config\*).
bool LoadConfigFromRegistry(Config& cfg);
bool SaveConfigToRegistry(const Config& cfg);

// Global singleton config access.
Config& GetConfig();
void SetConfig(const Config& cfg);

} // namespace qt
