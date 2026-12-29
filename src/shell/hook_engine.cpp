// QTTabBar Native MinHook Engine Implementation
// Fixes memory leaks, unguarded map dereferences, and unsafe GetClassName calls from legacy QTHookLib.

#include "hook_engine.h"
#include "com_guids.h"
#include "qt/qt_log.h"
#include "../../MinHook/MinHook.h"
#include <ole2.h>

namespace qt {

namespace {

HookCallbacks g_cb{};
volatile LONG g_init_guard = 0;
volatile LONG g_sb_guard   = 0;

#define QT_DECLARE_HOOK(ret, name, params)          \
    typedef ret (WINAPI *Fn_##name) params;         \
    static Fn_##name g_orig_##name = nullptr;       \
    static ret WINAPI Detour_##name params

QT_DECLARE_HOOK(HRESULT, CoCreateInstance,
    (REFCLSID rclsid, LPUNKNOWN pUnkOuter, DWORD dwClsContext, REFIID riid, LPVOID* ppv));
QT_DECLARE_HOOK(HRESULT, RegisterDragDrop,
    (HWND hwnd, LPDROPTARGET pDropTarget));
QT_DECLARE_HOOK(HRESULT, SHCreateShellFolderView,
    (const SFV_CREATE* pcsfv, IShellView** ppsv));
QT_DECLARE_HOOK(HRESULT, BrowseObject,
    (IShellBrowser* self, PCUIDLIST_RELATIVE pidl, UINT wFlags));
QT_DECLARE_HOOK(HRESULT, CreateViewWindow3,
    (IShellView3* self, IShellBrowser* psbOwner, IShellView* psvPrev,
     SV3CVW3_FLAGS dwViewFlags, FOLDERFLAGS dwMask, FOLDERFLAGS dwFlags,
     FOLDERVIEWMODE fvMode, const SHELLVIEWID* pvid, const RECT* prcView, HWND* phwndView));
QT_DECLARE_HOOK(HRESULT, MessageSFVCB,
    (IShellFolderViewCB* self, UINT uMsg, WPARAM wParam, LPARAM lParam));
QT_DECLARE_HOOK(HRESULT, TravelToEntry,
    (IQTTravelLogEx* self, IUnknown* punk, IQTTravelLogEntry* ptle));
QT_DECLARE_HOOK(HRESULT, OnActivateSelection,
    (IQTListControlHost* self, DWORD dwModifierKeys));
QT_DECLARE_HOOK(HRESULT, UpdateWindowList,
    (IUnknown* self));
QT_DECLARE_HOOK(HRESULT, SHOpenFolderAndSelectItems,
    (PCIDLIST_ABSOLUTE pidlFolder, UINT cidl, PCUITEMID_CHILD_ARRAY apidl, DWORD dwFlags));

template <typename FnPtr>
MH_STATUS CreateAndEnableHook(void* target, void* detour, FnPtr* orig, HookId id) {
    MH_STATUS st = MH_CreateHook(target, detour, reinterpret_cast<void**>(orig));
    if (st == MH_OK) {
        st = MH_EnableHook(target);
    }
    if (g_cb.on_hook_result) {
        g_cb.on_hook_result(id, static_cast<int>(st));
    }
    return st;
}

template <typename FnPtr>
MH_STATUS CreateComHook(IUnknown* punk, size_t vtable_idx, void* detour, FnPtr* orig, HookId id) {
    if (!punk) return MH_ERROR_NOT_EXECUTABLE;
    void** vtable = *reinterpret_cast<void***>(punk);
    return CreateAndEnableHook(vtable[vtable_idx], detour, orig, id);
}

// ============================================================================
// Detours
// ============================================================================
HRESULT WINAPI Detour_CoCreateInstance(REFCLSID rclsid, LPUNKNOWN pUnkOuter,
                                       DWORD dwClsContext, REFIID riid, LPVOID* ppv) {
    HRESULT hr = g_orig_CoCreateInstance(rclsid, pUnkOuter, dwClsContext, riid, ppv);
    if (SUCCEEDED(hr) && ppv && *ppv && IsEqualCLSID(rclsid, CLSID_NamespaceTreeControl)) {
        PostThreadMessageW(GetCurrentThreadId(), HookEngine::Instance().MsgNewTreeControl(),
                           reinterpret_cast<WPARAM>(*ppv), 0);
    }
    return hr;
}

HRESULT WINAPI Detour_RegisterDragDrop(HWND hwnd, LPDROPTARGET pDropTarget) {
    LPDROPTARGET* ppDropTarget = &pDropTarget;
    SendMessageW(hwnd, HookEngine::Instance().MsgRegisterDragDrop(),
                 reinterpret_cast<WPARAM>(ppDropTarget), 0);
    return g_orig_RegisterDragDrop(hwnd, *ppDropTarget);
}

HRESULT WINAPI Detour_SHCreateShellFolderView(const SFV_CREATE* pcsfv, IShellView** ppsv) {
    HRESULT hr = g_orig_SHCreateShellFolderView(pcsfv, ppsv);
    if (SUCCEEDED(hr) && ppsv && *ppsv) {
        ComPtr<IUnknown> defView;
        if (defView.QueryFrom(*ppsv, IID_QT_CDefView)) {
            if (pcsfv && pcsfv->psfvcb) {
                CreateComHook(pcsfv->psfvcb, 3, reinterpret_cast<void*>(&Detour_MessageSFVCB),
                              &g_orig_MessageSFVCB, HookId::MessageSFVCB);
            }
            ComPtr<IShellView3> psv3;
            if (psv3.QueryFrom(*ppsv, IID_IShellView3)) {
                CreateComHook(psv3.Get(), 20, reinterpret_cast<void*>(&Detour_CreateViewWindow3),
                              &g_orig_CreateViewWindow3, HookId::CreateViewWindow3);
            }
            ComPtr<IQTListControlHost> plch;
            if (plch.QueryFrom(*ppsv, IID_QT_IListControlHost)) {
                CreateComHook(plch.Get(), 3, reinterpret_cast<void*>(&Detour_OnActivateSelection),
                              &g_orig_OnActivateSelection, HookId::OnActivateSelection);
            }
            MH_DisableHook(reinterpret_cast<void*>(&SHCreateShellFolderView));
        }
    }
    return hr;
}

HRESULT WINAPI Detour_SHOpenFolderAndSelectItems(PCIDLIST_ABSOLUTE pidlFolder, UINT cidl,
                                                 PCUITEMID_CHILD_ARRAY apidl, DWORD dwFlags) {
    HRESULT hr = g_orig_SHOpenFolderAndSelectItems(pidlFolder, cidl, apidl, dwFlags);
    if (SUCCEEDED(hr)) {
        PostThreadMessageW(GetCurrentThreadId(), HookEngine::Instance().MsgSelectFile(),
                           static_cast<WPARAM>(dwFlags), reinterpret_cast<LPARAM>(apidl));
    }
    return hr;
}

HRESULT WINAPI Detour_BrowseObject(IShellBrowser* self, PCUIDLIST_RELATIVE pidl, UINT wFlags) {
    HWND hwnd = nullptr;
    LRESULT veto = 0;
    if (self && SUCCEEDED(self->GetWindow(&hwnd)) && hwnd) {
        HWND parent = GetParent(hwnd);
        if (parent) hwnd = parent;
        veto = SendMessageW(hwnd, HookEngine::Instance().MsgBrowseObject(),
                            reinterpret_cast<WPARAM>(&wFlags), reinterpret_cast<LPARAM>(pidl));
    }
    return (veto == 0) ? g_orig_BrowseObject(self, pidl, wFlags) : S_FALSE;
}

HRESULT WINAPI Detour_CreateViewWindow3(IShellView3* self, IShellBrowser* psbOwner,
                                        IShellView* psvPrev, SV3CVW3_FLAGS dwViewFlags,
                                        FOLDERFLAGS dwMask, FOLDERFLAGS dwFlags,
                                        FOLDERVIEWMODE fvMode, const SHELLVIEWID* pvid,
                                        const RECT* prcView, HWND* phwndView) {
    HWND hwnd = nullptr;
    if (psbOwner && SUCCEEDED(psbOwner->GetWindow(&hwnd)) && hwnd) {
        HWND parent = GetParent(hwnd);
        if (parent) hwnd = parent;
        if (SendMessageW(hwnd, HookEngine::Instance().MsgHeaderInAllViews(), 0, 0) != 0) {
            dwMask  = static_cast<FOLDERFLAGS>(dwMask | FWF_NOHEADERINALLVIEWS);
            dwFlags = static_cast<FOLDERFLAGS>(dwFlags & ~FWF_NOHEADERINALLVIEWS);
        }
    }
    return g_orig_CreateViewWindow3(self, psbOwner, psvPrev, dwViewFlags,
                                    dwMask, dwFlags, fvMode, pvid, prcView, phwndView);
}

HRESULT WINAPI Detour_MessageSFVCB(IShellFolderViewCB* self, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    constexpr UINT kSfvmSelectionChanged = 8;
    constexpr UINT kSfvmListRefreshed    = 17;
    if (uMsg == kSfvmListRefreshed && wParam != 0) {
        PostThreadMessageW(GetCurrentThreadId(), HookEngine::Instance().MsgListRefreshed(), 0, 0);
    } else if (uMsg == kSfvmSelectionChanged) {
        PostThreadMessageW(GetCurrentThreadId(), HookEngine::Instance().MsgSelectFile(), wParam, lParam);
    }
    return g_orig_MessageSFVCB(self, uMsg, wParam, lParam);
}

HRESULT WINAPI Detour_TravelToEntry(IQTTravelLogEx* self, IUnknown* punk, IQTTravelLogEntry* ptle) {
    LRESULT veto = 0;
    ComPtr<IShellBrowser> psb;
    if (punk && psb.QueryFrom(punk, IID_IShellBrowser)) {
        HWND hwnd = nullptr;
        if (SUCCEEDED(psb->GetWindow(&hwnd)) && hwnd) {
            HWND parent = GetParent(hwnd);
            if (parent) hwnd = parent;
            UINT wFlags = SBSP_NAVIGATEBACK | SBSP_SAMEBROWSER;
            veto = SendMessageW(hwnd, HookEngine::Instance().MsgBrowseObject(),
                                reinterpret_cast<WPARAM>(&wFlags), 0);
        }
    }
    return (veto == 0) ? g_orig_TravelToEntry(self, punk, ptle) : S_OK;
}

HRESULT WINAPI Detour_OnActivateSelection(IQTListControlHost* self, DWORD dwModifierKeys) {
    LRESULT handled = 0;
    ComPtr<IShellView> psv;
    if (self && psv.QueryFrom(self, IID_IShellView)) {
        HWND hwnd = nullptr;
        if (SUCCEEDED(psv->GetWindow(&hwnd)) && hwnd) {
            handled = SendMessageW(hwnd, HookEngine::Instance().MsgActivateSel(),
                                   reinterpret_cast<WPARAM>(&dwModifierKeys), 0);
        }
    }
    return (handled == 0) ? g_orig_OnActivateSelection(self, dwModifierKeys) : S_OK;
}

HRESULT WINAPI Detour_UpdateWindowList(IUnknown* self) {
    HRESULT hr = g_orig_UpdateWindowList(self);
    ComPtr<IShellBrowser> psb;
    if (self && psb.QueryFrom(self, IID_IShellBrowser)) {
        HWND hwnd = nullptr;
        if (SUCCEEDED(psb->GetWindow(&hwnd)) && hwnd) {
            HWND parent = GetParent(hwnd);
            if (parent) hwnd = parent;
            IDispatch* pdispRaw = nullptr;
            if (SendMessageW(parent ? parent : hwnd, HookEngine::Instance().MsgCheckPulse(),
                             0, reinterpret_cast<LPARAM>(&pdispRaw)) != 0 && pdispRaw) {
                ComPtr<IDispatch> pdisp(pdispRaw, false);
                ComPtr<IShellWindows> psw;
                if (psw.CoCreate(CLSID_ShellWindows, IID_IShellWindows, CLSCTX_ALL)) {
                    long cookie = 0;
                    if (SUCCEEDED(psw->Register(pdisp.Get(), static_cast<long>(reinterpret_cast<INT_PTR>(hwnd)),
                                                SWC_EXPLORER, &cookie))) {
                        psw->Revoke(cookie);
                    }
                }
            }
        }
    }
    return hr;
}

} // namespace

HookEngine& HookEngine::Instance() {
    static HookEngine inst;
    return inst;
}

bool HookEngine::Initialize(const HookCallbacks& cb) {
    if (InterlockedCompareExchange(&g_init_guard, 1, 0) != 0) {
        return initialized_;
    }

    g_cb = cb;
    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) {
        LogError(L"HookEngine::Initialize", L"MH_Initialize failed");
        InterlockedExchange(&g_init_guard, 0);
        return false;
    }

    wm_register_drag_drop_  = RegisterWindowMessageW(L"QTTabBar_RegisterDragDrop");
    wm_new_tree_control_    = RegisterWindowMessageW(L"QTTabBar_NewTreeControl");
    wm_browse_object_       = RegisterWindowMessageW(L"QTTabBar_BrowseObject");
    wm_header_in_all_views_ = RegisterWindowMessageW(L"QTTabBar_HeaderInAllViews");
    wm_list_refreshed_      = RegisterWindowMessageW(L"QTTabBar_ListRefreshed");
    wm_activate_sel_        = RegisterWindowMessageW(L"QTTabBar_ActivateSelection");
    wm_check_pulse_         = RegisterWindowMessageW(L"QTTabBar_CheckPulse");
    wm_select_file_         = RegisterWindowMessageW(L"QTTabBar_SelectFile");

    CreateAndEnableHook(reinterpret_cast<void*>(&CoCreateInstance),
                        reinterpret_cast<void*>(&Detour_CoCreateInstance),
                        &g_orig_CoCreateInstance, HookId::CoCreateInstance);
    CreateAndEnableHook(reinterpret_cast<void*>(&RegisterDragDrop),
                        reinterpret_cast<void*>(&Detour_RegisterDragDrop),
                        &g_orig_RegisterDragDrop, HookId::RegisterDragDrop);
    CreateAndEnableHook(reinterpret_cast<void*>(&SHCreateShellFolderView),
                        reinterpret_cast<void*>(&Detour_SHCreateShellFolderView),
                        &g_orig_SHCreateShellFolderView, HookId::SHCreateShellFolderView);
    CreateAndEnableHook(reinterpret_cast<void*>(&SHOpenFolderAndSelectItems),
                        reinterpret_cast<void*>(&Detour_SHOpenFolderAndSelectItems),
                        &g_orig_SHOpenFolderAndSelectItems, HookId::SHOpenFolderAndSelectItems);

    initialized_ = true;
    LogInfo(L"HookEngine initialized cleanly");
    return true;
}

bool HookEngine::InstallShellBrowserHooks(IShellBrowser* psb) {
    if (!psb || !initialized_) return false;
    if (InterlockedCompareExchange(&g_sb_guard, 1, 0) != 0) {
        return browser_hooks_done_;
    }

    CreateComHook(psb, 11, reinterpret_cast<void*>(&Detour_BrowseObject),
                  &g_orig_BrowseObject, HookId::BrowseObject);

    ComPtr<IQTShellBrowserService7> psbs7;
    ComPtr<IQTShellBrowserServiceVista> psbsv;
    ComPtr<IQTTravelLog> ptl;

    if (psbs7.QueryFrom(psb, IID_QT_IShellBrowserService7)) {
        CreateComHook(psbs7.Get(), 10, reinterpret_cast<void*>(&Detour_UpdateWindowList),
                      &g_orig_UpdateWindowList, HookId::UpdateWindowList);
        psbs7->GetTravelLog(ptl.Put());
    } else if (psbsv.QueryFrom(psb, IID_QT_IShellBrowserServiceVista)) {
        CreateComHook(psbsv.Get(), 17, reinterpret_cast<void*>(&Detour_UpdateWindowList),
                      &g_orig_UpdateWindowList, HookId::UpdateWindowList);
        psbsv->GetTravelLog(ptl.Put());
    }

    if (ptl) {
        ComPtr<IQTTravelLogEx> ptlex;
        if (ptlex.QueryFrom(ptl.Get(), IID_QT_ITravelLogEx)) {
            CreateComHook(ptlex.Get(), 11, reinterpret_cast<void*>(&Detour_TravelToEntry),
                          &g_orig_TravelToEntry, HookId::TravelToEntry);
        }
    }

    browser_hooks_done_ = true;
    return true;
}

void HookEngine::Shutdown() {
    if (InterlockedCompareExchange(&g_init_guard, 0, 1) == 1) {
        MH_Uninitialize();
        initialized_ = false;
        browser_hooks_done_ = false;
        InterlockedExchange(&g_sb_guard, 0);
    }
}

} // namespace qt
