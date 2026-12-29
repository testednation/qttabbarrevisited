// QTTabBar Native MinHook Engine (Replaces legacy QTHookLib.dll with bug fixes & thread safety)

#pragma once

#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include "qt/qt_enums.h"

namespace qt {

struct HookCallbacks {
    void (*on_hook_result)(HookId id, int status) = nullptr;
    bool (*on_new_window)(PCIDLIST_ABSOLUTE pidl) = nullptr;
};

class HookEngine {
public:
    static HookEngine& Instance();

    bool Initialize(const HookCallbacks& cb);
    bool InstallShellBrowserHooks(IShellBrowser* psb);
    void Shutdown();

    bool IsInitialized() const { return initialized_; }

    // Registered window messages shared with Explorer bands
    UINT MsgRegisterDragDrop() const { return wm_register_drag_drop_; }
    UINT MsgNewTreeControl()   const { return wm_new_tree_control_; }
    UINT MsgBrowseObject()     const { return wm_browse_object_; }
    UINT MsgHeaderInAllViews() const { return wm_header_in_all_views_; }
    UINT MsgListRefreshed()    const { return wm_list_refreshed_; }
    UINT MsgActivateSel()      const { return wm_activate_sel_; }
    UINT MsgCheckPulse()       const { return wm_check_pulse_; }
    UINT MsgSelectFile()       const { return wm_select_file_; }

private:
    HookEngine() = default;

    bool initialized_        = false;
    bool browser_hooks_done_ = false;
    UINT wm_register_drag_drop_  = 0;
    UINT wm_new_tree_control_    = 0;
    UINT wm_browse_object_       = 0;
    UINT wm_header_in_all_views_ = 0;
    UINT wm_list_refreshed_      = 0;
    UINT wm_activate_sel_        = 0;
    UINT wm_check_pulse_         = 0;
    UINT wm_select_file_         = 0;
};

} // namespace qt
