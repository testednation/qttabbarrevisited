// QTTabBar Native C/C++ Reimplementation
// Copyright (C) 2007-2026 Quizo, Paul Accisano, indiff, QTTabBarRevisited Contributors
// Licensed under GNU GPL v3.

#pragma once

#include <cstdint>

#define QTTABBAR_VERSION_MAJOR 2
#define QTTABBAR_VERSION_MINOR 0
#define QTTABBAR_VERSION_PATCH 0
#define QTTABBAR_VERSION_BUILD 0
#define QTTABBAR_VERSION_STR   "2.0.0"
#define QTTABBAR_VERSION_WSTR  L"2.0.0"
#define QTTABBAR_PRODUCT_NAME  L"QTTabBar Revisited (Native C++)"

namespace qt {

// Registry paths — 100% compatible with classic QTTabBar HKCU layout.
namespace reg {
    inline constexpr wchar_t kRoot[]           = L"Software\\QTTabBar\\";
    inline constexpr wchar_t kConfig[]         = L"Software\\QTTabBar\\Config\\";
    inline constexpr wchar_t kConfigSkin[]     = L"Software\\QTTabBar\\Config\\Skin\\";
    inline constexpr wchar_t kGroups[]         = L"Software\\QTTabBar\\Groups\\";
    inline constexpr wchar_t kApps[]           = L"Software\\QTTabBar\\UserApps\\";
    inline constexpr wchar_t kShared[]         = L"Software\\QTTabBar\\Shared\\";
    inline constexpr wchar_t kPlugins[]        = L"Software\\QTTabBar\\Plugins\\";
    inline constexpr wchar_t kPersonalize[]    = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    inline constexpr wchar_t kBhoKey[]         = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\";
    inline constexpr wchar_t kCtxMenuBgKey[]   = L"Directory\\Background\\shellex\\ContextMenuHandlers\\QTTabBar";
} // namespace reg

// Classic QTTabBar COM CLSID strings (exact parity with Explorer deskbands & BHOs).
namespace clsid_str {
    inline constexpr wchar_t kTabBar[]         = L"{D2BF470E-ED1C-487F-A333-2BD8835EB6CE}";
    inline constexpr wchar_t kButtonBar[]      = L"{D2BF470E-ED1C-487F-A666-2BD8835EB6CE}";
    inline constexpr wchar_t kDesktopTool[]    = L"{D2BF470E-ED1C-487F-A555-2BD8835EB6CE}";
    inline constexpr wchar_t kAutoLoader[]     = L"{D2BF470E-ED1C-487F-A777-2BD8835EB6CE}";
    inline constexpr wchar_t kContextMenu[]    = L"{B3FFB6A3-3BC5-4D2F-8C49-6432D7174A3E}";
    inline constexpr wchar_t kSecondViewBar[]  = L"{D2BF470E-ED1C-487F-A888-2BD8835EB6CE}";
} // namespace clsid_str

// Cross-process IPC window class & message names.
namespace ipc {
    inline constexpr wchar_t kManagerWindowClass[] = L"QTTabBarNative_IPC_Hub";
    inline constexpr wchar_t kOptionsWindowClass[] = L"QTTabBarNative_Options";
    inline constexpr wchar_t kHashWindowClass[]    = L"QTTabBarNative_HashComputer";
    inline constexpr wchar_t kSwitcherWindowClass[]= L"QTTabBarNative_TabSwitcher";
    inline constexpr wchar_t kPreviewWindowClass[] = L"QTTabBarNative_PreviewTip";
    inline constexpr wchar_t kSubDirWindowClass[]  = L"QTTabBarNative_SubDirTip";
    inline constexpr wchar_t kTabStripClass[]      = L"QTTabBarNative_TabStrip";
    inline constexpr wchar_t kButtonBarClass[]     = L"QTTabBarNative_ButtonBar";
    inline constexpr wchar_t kDesktopToolClass[]   = L"QTTabBarNative_DesktopTool";

    inline constexpr uint32_t kCopyDataOpenPath     = 0x51540001u;
    inline constexpr uint32_t kCopyDataBroadcastCfg = 0x51540002u;
    inline constexpr uint32_t kCopyDataMergeTabs    = 0x51540003u;
    inline constexpr uint32_t kCopyDataGroupsSync   = 0x51540004u;
    inline constexpr uint32_t kCopyDataAppsSync     = 0x51540005u;
    inline constexpr uint32_t kCopyDataShowOptions  = 0x51540006u;
} // namespace ipc

inline constexpr int kFirstMouseOnlyAction = 1000;
inline constexpr int kFlagKeyEnabled       = 0x100000;

} // namespace qt
