// QTTabBar Enum Display Names

#include "qt/qt_enums.h"

namespace qt {

const wchar_t* BindActionName(BindAction action) {
    switch (action) {
        case BindAction::GoBack:                return L"Go Back";
        case BindAction::GoForward:             return L"Go Forward";
        case BindAction::GoFirst:               return L"Go to First";
        case BindAction::GoLast:                return L"Go to Last";
        case BindAction::NextTab:               return L"Next Tab";
        case BindAction::PreviousTab:           return L"Previous Tab";
        case BindAction::FirstTab:              return L"First Tab";
        case BindAction::LastTab:               return L"Last Tab";
        case BindAction::SwitchToLastActivated: return L"Switch to Last Activated Tab";
        case BindAction::NewTab:                return L"New Tab";
        case BindAction::NewWindow:             return L"New Window";
        case BindAction::MergeWindows:          return L"Merge Windows";
        case BindAction::CloseCurrent:          return L"Close Current Tab";
        case BindAction::CloseAllButCurrent:    return L"Close All But Current";
        case BindAction::CloseLeft:             return L"Close Tabs to Left";
        case BindAction::CloseRight:            return L"Close Tabs to Right";
        case BindAction::CloseWindow:           return L"Close Window";
        case BindAction::RestoreLastClosed:     return L"Restore Last Closed Tab";
        case BindAction::CloneCurrent:          return L"Clone Current Tab";
        case BindAction::TearOffCurrent:        return L"Tear Off Current Tab";
        case BindAction::LockCurrent:           return L"Lock Current Tab";
        case BindAction::LockAll:               return L"Lock All Tabs";
        case BindAction::BrowseFolder:          return L"Browse Folder";
        case BindAction::CreateNewGroup:        return L"Create New Group";
        case BindAction::ShowOptions:           return L"Options";
        case BindAction::ShowToolbarMenu:       return L"Show Toolbar Menu";
        case BindAction::ShowTabMenuCurrent:    return L"Show Tab Menu";
        case BindAction::ShowGroupMenu:         return L"Show Groups Menu";
        case BindAction::ShowUserAppsMenu:      return L"Show Applications Menu";
        case BindAction::ShowRecentTabsMenu:    return L"Show Recently Closed Menu";
        case BindAction::ShowRecentFilesMenu:   return L"Show Recent Files Menu";
        case BindAction::NewFile:               return L"Create New File";
        case BindAction::NewFolder:             return L"Create New Folder";
        case BindAction::CopySelectedPaths:     return L"Copy Selected Paths";
        case BindAction::CopySelectedNames:     return L"Copy Selected Names";
        case BindAction::CopyCurrentFolderPath: return L"Copy Current Folder Path";
        case BindAction::CopyCurrentFolderName: return L"Copy Current Folder Name";
        case BindAction::ChecksumSelected:      return L"Show File Hash";
        case BindAction::ToggleTopMost:         return L"Toggle Always on Top";
        case BindAction::TransparencyPlus:      return L"Increase Transparency";
        case BindAction::TransparencyMinus:     return L"Decrease Transparency";
        case BindAction::FocusFileList:         return L"Focus File List";
        case BindAction::FocusSearchBarReal:    return L"Focus Explorer Search";
        case BindAction::FocusSearchBarBBar:    return L"Focus Filter Box";
        case BindAction::ShowSDTSelected:       return L"Show Subfolder Tip";
        case BindAction::SendToTray:            return L"Send Window to Tray";
        case BindAction::FocusTabBar:           return L"Focus Tab Bar";
        case BindAction::SortTabsByName:        return L"Sort Tabs by Name";
        case BindAction::SortTabsByPath:        return L"Sort Tabs by Path";
        case BindAction::SortTabsByActive:      return L"Sort Tabs by Activity";
        case BindAction::Nothing:               return L"Nothing";
        case BindAction::UpOneLevel:            return L"Up One Level";
        case BindAction::Refresh:               return L"Refresh";
        case BindAction::Paste:                 return L"Paste";
        case BindAction::Maximize:              return L"Maximize";
        case BindAction::Minimize:              return L"Minimize";
        case BindAction::ItemOpenInNewTab:      return L"Open in New Tab";
        case BindAction::ItemOpenInNewTabNoSel: return L"Open in Background Tab";
        case BindAction::ItemOpenInNewWindow:   return L"Open in New Window";
        case BindAction::ItemCut:               return L"Cut";
        case BindAction::ItemCopy:              return L"Copy";
        case BindAction::ItemDelete:            return L"Delete";
        case BindAction::ItemProperties:        return L"Properties";
        case BindAction::CopyItemPath:          return L"Copy Path";
        case BindAction::CopyItemName:          return L"Copy Name";
        case BindAction::ChecksumItem:          return L"Compute Checksum";
        case BindAction::CloseTab:              return L"Close Tab";
        case BindAction::CloseLeftTab:          return L"Close Left Tabs";
        case BindAction::CloseRightTab:         return L"Close Right Tabs";
        case BindAction::UpOneLevelTab:         return L"Up One Level";
        case BindAction::LockTab:               return L"Lock Tab";
        case BindAction::ShowTabMenu:           return L"Show Tab Menu";
        case BindAction::TearOffTab:            return L"Tear Off Tab";
        case BindAction::CloneTab:              return L"Clone Tab";
        case BindAction::CopyTabPath:           return L"Copy Tab Path";
        case BindAction::TabProperties:         return L"Tab Properties";
        case BindAction::ShowTabSubfolderMenu:  return L"Subfolder Menu";
        case BindAction::CloseAllButThis:       return L"Close Others";
        case BindAction::OpenCmd:               return L"Open Terminal Here";
        case BindAction::ItemsOpenInNewTabNoSel:return L"Open Selected in Background Tabs";
        case BindAction::SortTab:               return L"Sort Tabs";
        case BindAction::TurnOffRepeat:         return L"Remove Duplicate Tabs";
        default:                                return L"Unknown";
    }
}

const wchar_t* ButtonIndexName(int32_t id) {
    switch (id) {
        case BII_SEPARATOR:           return L"Separator";
        case BII_NAVIGATION_BACK:     return L"Back";
        case BII_NAVIGATION_FWRD:     return L"Forward";
        case BII_GROUP:               return L"Groups";
        case BII_RECENTTAB:           return L"Recent";
        case BII_APPLICATIONLAUNCHER: return L"Apps";
        case BII_NEWWINDOW:           return L"New Window";
        case BII_CLONE:               return L"Clone";
        case BII_LOCK:                return L"Lock";
        case BII_MISCTOOL:            return L"Copy Tools";
        case BII_TOPMOST:             return L"TopMost";
        case BII_CLOSE_CURRENT:       return L"Close";
        case BII_CLOSE_ALLBUTCURRENT: return L"Close Others";
        case BII_CLOSE_WINDOW:        return L"Close Window";
        case BII_CLOSE_LEFT:          return L"Close Left";
        case BII_CLOSE_RIGHT:         return L"Close Right";
        case BII_GOUPONELEVEL:        return L"Up";
        case BII_REFRESH_SHELLBROWSER:return L"Refresh";
        case BII_SHELLSEARCH:         return L"Search";
        case BII_WINDOWOPACITY:       return L"Opacity";
        case BII_FILTERBAR:           return L"Filter";
        case BII_OPTION:              return L"Options";
        default:                      return L"Plugin";
    }
}

} // namespace qt
