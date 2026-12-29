// QTTabBar Native C/C++ Reimplementation
// Persisted enum contracts — NEVER reorder existing numeric values.
// Matches QTTabBar.Tests/EnumContractTests.cs for 100% settings compatibility.

#pragma once

#include <cstdint>
#include "qt_version.h"

namespace qt {

enum class TabPos : int32_t {
    Rightmost  = 0,
    Right      = 1,
    Left       = 2,
    Leftmost   = 3,
    LastActive = 4,
};

enum class StretchMode : int32_t {
    Full = 0,
    Real = 1,
    Tile = 2,
};

enum class MouseTarget : int32_t {
    Anywhere           = 0,
    Tab                = 1,
    TabBarBackground   = 2,
    FolderLink         = 3,
    ExplorerItem       = 4,
    ExplorerBackground = 5,
};

// Bitmask flags for mouse chords — powers of two, exact registry parity.
enum class MouseChord : uint32_t {
    None   = 0,
    Shift  = 1,
    Ctrl   = 2,
    Alt    = 4,
    Left   = 8,
    Right  = 16,
    Middle = 32,
    Double = 64,
    X1     = 128,
    X2     = 256,
};

inline constexpr MouseChord operator|(MouseChord a, MouseChord b) {
    return static_cast<MouseChord>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}
inline constexpr MouseChord operator&(MouseChord a, MouseChord b) {
    return static_cast<MouseChord>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}
inline constexpr bool HasFlag(MouseChord mask, MouseChord flag) {
    return (static_cast<uint32_t>(mask) & static_cast<uint32_t>(flag)) == static_cast<uint32_t>(flag);
}

// WARNING: Numeric ordinals are persisted directly in user registry settings.
// Only append new values at the end; never renumber existing entries.
enum class BindAction : int32_t {
    GoBack                = 0,
    GoForward             = 1,
    GoFirst               = 2,
    GoLast                = 3,
    NextTab               = 4,
    PreviousTab           = 5,
    FirstTab              = 6,
    LastTab               = 7,
    SwitchToLastActivated = 8,
    NewTab                = 9,
    NewWindow             = 10,
    MergeWindows          = 11,
    CloseCurrent          = 12,
    CloseAllButCurrent    = 13,
    CloseLeft             = 14,
    CloseRight            = 15,
    CloseWindow           = 16,
    RestoreLastClosed     = 17,
    CloneCurrent          = 18,
    TearOffCurrent        = 19,
    LockCurrent           = 20,
    LockAll               = 21,
    BrowseFolder          = 22,
    CreateNewGroup        = 23,
    ShowOptions           = 24,
    ShowToolbarMenu       = 25,
    ShowTabMenuCurrent    = 26,
    ShowGroupMenu         = 27,
    ShowUserAppsMenu      = 28,
    ShowRecentTabsMenu    = 29,
    ShowRecentFilesMenu   = 30,
    NewFile               = 31,
    NewFolder             = 32,
    CopySelectedPaths     = 33,
    CopySelectedNames     = 34,
    CopyCurrentFolderPath = 35,
    CopyCurrentFolderName = 36,
    ChecksumSelected      = 37,
    ToggleTopMost         = 38,
    TransparencyPlus      = 39,
    TransparencyMinus     = 40,
    FocusFileList         = 41,
    FocusSearchBarReal    = 42,
    FocusSearchBarBBar    = 43,
    ShowSDTSelected       = 44,
    SendToTray            = 45,
    FocusTabBar           = 46,
    SortTabsByName        = 47,
    SortTabsByPath        = 48,
    SortTabsByActive      = 49,

    KEYBOARD_ACTION_COUNT = 50,

    // Mouse-only actions starting at FIRST_MOUSE_ONLY_ACTION (1000).
    Nothing               = kFirstMouseOnlyAction,
    UpOneLevel,
    Refresh,
    Paste,
    Maximize,
    Minimize,

    // Item actions
    ItemOpenInNewTab,
    ItemOpenInNewTabNoSel,
    ItemOpenInNewWindow,
    ItemCut,
    ItemCopy,
    ItemDelete,
    ItemProperties,
    CopyItemPath,
    CopyItemName,
    ChecksumItem,

    // Tab actions
    CloseTab,
    CloseLeftTab,
    CloseRightTab,
    UpOneLevelTab,
    LockTab,
    ShowTabMenu,
    TearOffTab,
    CloneTab,
    CopyTabPath,
    TabProperties,
    ShowTabSubfolderMenu,
    CloseAllButThis,

    // Extended actions
    OpenCmd,
    ItemsOpenInNewTabNoSel,
    SortTab,
    TurnOffRepeat,
    KEYBOARD_ACTION_COUNT2
};

// Classic QTButtonBar internal button IDs.
enum ButtonIndex : int32_t {
    BII_NAVIGATION_DROPDOWN = -1,
    BII_SEPARATOR           = 0,
    BII_NAVIGATION_BACK     = 1,
    BII_NAVIGATION_FWRD     = 2,
    BII_GROUP               = 3,
    BII_RECENTTAB           = 4,
    BII_APPLICATIONLAUNCHER = 5,
    BII_NEWWINDOW           = 6,
    BII_CLONE               = 7,
    BII_LOCK                = 8,
    BII_MISCTOOL            = 9,
    BII_TOPMOST             = 10,
    BII_CLOSE_CURRENT       = 11,
    BII_CLOSE_ALLBUTCURRENT = 12,
    BII_CLOSE_WINDOW        = 13,
    BII_CLOSE_LEFT          = 14,
    BII_CLOSE_RIGHT         = 15,
    BII_GOUPONELEVEL        = 16,
    BII_REFRESH_SHELLBROWSER= 17,
    BII_SHELLSEARCH         = 18,
    BII_WINDOWOPACITY       = 19,
    BII_FILTERBAR           = 20,
    BII_OPTION              = 21,
    BII_INTERNAL_COUNT      = 22
};

enum class HashAlgorithm : int32_t {
    MD5    = 0,
    SHA1   = 1,
    SHA256 = 2,
    SHA512 = 3,
};

enum class HookId : int32_t {
    CoCreateInstance           = 0,
    RegisterDragDrop           = 1,
    SHCreateShellFolderView    = 2,
    BrowseObject               = 3,
    CreateViewWindow3          = 4,
    MessageSFVCB               = 5,
    UiaReturnRawElementProvider= 6,
    QueryInterface             = 7,
    TravelToEntry              = 8,
    OnActivateSelection        = 9,
    SetNavigationState         = 10,
    ShowWindow                 = 11,
    UpdateWindowList           = 12,
    CreateWindowExW            = 13,
    DestroyWindow              = 14,
    BeginPaint                 = 15,
    FillRect                   = 16,
    CreateCompatibleDC         = 17,
    SHOpenFolderAndSelectItems = 18,
    ShellExecuteW              = 19,
};

const wchar_t* BindActionName(BindAction action);
const wchar_t* ButtonIndexName(int32_t id);

} // namespace qt
