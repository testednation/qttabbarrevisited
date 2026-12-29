// QTTabBar Native COM Band Objects, AutoLoader BHO & Folder Background Context Menu
// Replaces BandObjectLib.dll + QTTabBarClass + QTButtonBar + QTDesktopTool + AutoLoader + ContextMenuOptions.

#pragma once

#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <exdisp.h>
#include <olectl.h>
#include <string>
#include "com_guids.h"
#include "shell_browser.h"
#include "qt/qt_tab_model.h"
#include "../ui/tab_strip.h"
#include "../ui/button_bar.h"
#include "../ui/popups.h"
#include "../ui/hash_dialog.h"
#include "../ui/options_dialog.h"

namespace qt {

// ============================================================================
// Base COM DeskBand implementing IDeskBand2, IDeskBand, IDockingWindow,
// IOleWindow, IObjectWithSite, IInputObject, IPersistStream
// ============================================================================
class BandObjectBase : public IDeskBand2,
                       public IObjectWithSite,
                       public IInputObject,
                       public IPersistStream {
public:
    BandObjectBase(REFCLSID clsid, const wchar_t* title);
    virtual ~BandObjectBase();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IOleWindow
    HRESULT STDMETHODCALLTYPE GetWindow(HWND* phwnd) override;
    HRESULT STDMETHODCALLTYPE ContextSensitiveHelp(BOOL fEnterMode) override;

    // IDockingWindow
    HRESULT STDMETHODCALLTYPE ShowDW(BOOL fShow) override;
    HRESULT STDMETHODCALLTYPE CloseDW(DWORD dwReserved) override;
    HRESULT STDMETHODCALLTYPE ResizeBorderDW(LPCRECT prcBorder, IUnknown* punkToolbarSite, BOOL fReserved) override;

    // IDeskBand
    HRESULT STDMETHODCALLTYPE GetBandInfo(DWORD dwBandID, DWORD dwViewMode, DESKBANDINFO* pdbi) override;

    // IDeskBand2
    HRESULT STDMETHODCALLTYPE CanRenderComposited(BOOL* pfCanRenderComposited) override;
    HRESULT STDMETHODCALLTYPE SetCompositionState(BOOL fCompositionEnabled) override;
    HRESULT STDMETHODCALLTYPE GetCompositionState(BOOL* pfCompositionEnabled) override;

    // IObjectWithSite
    HRESULT STDMETHODCALLTYPE SetSite(IUnknown* pUnkSite) override;
    HRESULT STDMETHODCALLTYPE GetSite(REFIID riid, void** ppvSite) override;

    // IInputObject
    HRESULT STDMETHODCALLTYPE UIActivateIO(BOOL fActivate, MSG* pMsg) override;
    HRESULT STDMETHODCALLTYPE HasFocusIO() override;
    HRESULT STDMETHODCALLTYPE TranslateAcceleratorIO(MSG* pMsg) override;

    // IPersist / IPersistStream
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID* pClassID) override;
    HRESULT STDMETHODCALLTYPE IsDirty() override;
    HRESULT STDMETHODCALLTYPE Load(IStream* pStm) override;
    HRESULT STDMETHODCALLTYPE Save(IStream* pStm, BOOL fClearDirty) override;
    HRESULT STDMETHODCALLTYPE GetSizeMax(ULARGE_INTEGER* pcbSize) override;

protected:
    virtual HWND OnCreateBandWindow(HWND parent) = 0;
    virtual void OnDestroyBandWindow() = 0;
    virtual int  GetDesiredHeight() const { return 34; }
    virtual int  GetMinWidth() const { return 120; }
    virtual void OnSiteAttached() {}
    virtual void OnSiteDetached() {}

    volatile LONG          ref_count_ = 1;
    CLSID                  clsid_{};
    std::wstring           title_;
    HWND                   parent_hwnd_ = nullptr;
    HWND                   band_hwnd_   = nullptr;
    DWORD                  band_id_     = 0;
    BOOL                   composition_ = TRUE;
    ComPtr<IUnknown>       site_;
    ComPtr<IInputObjectSite> input_site_;
    ShellBrowserController browser_;
};

// ============================================================================
// QTTabBarBand — Main Explorer Tab Bar DeskBand (CLSID_QTTabBar)
// ============================================================================
class QTTabBarBand : public BandObjectBase {
public:
    QTTabBarBand();
    ~QTTabBarBand() override;

    void ExecuteBindAction(BindAction action, int tab_idx = -1);

protected:
    HWND OnCreateBandWindow(HWND parent) override;
    void OnDestroyBandWindow() override;
    int  GetDesiredHeight() const override;
    void OnSiteAttached() override;
    void OnSiteDetached() override;

private:
    void AttachExplorerViewSubclass();
    void DetachExplorerViewSubclass();
    static LRESULT CALLBACK ExplorerViewSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                     UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

    TabBarModel         model_;
    ui::TabStripControl strip_;
    ui::PreviewTooltipWnd preview_;
    ui::SubDirTipWnd    sdt_;
    ui::TabSwitcherWnd  switcher_;
    ui::HashDialogWnd   hash_dlg_;
    ui::OptionsDialogWnd options_dlg_;
    HWND                subclassed_view_ = nullptr;
};

// ============================================================================
// QTButtonBarBand — Explorer Command ButtonBar DeskBand (CLSID_QTButtonBar)
// ============================================================================
class QTButtonBarBand : public BandObjectBase {
public:
    QTButtonBarBand();
    ~QTButtonBarBand() override;

protected:
    HWND OnCreateBandWindow(HWND parent) override;
    void OnDestroyBandWindow() override;
    int  GetDesiredHeight() const override;
    void OnSiteAttached() override;

private:
    void HandleButtonClick(int32_t button_id, POINT popup_pt);

    ui::ButtonBarControl bar_;
    ui::OptionsDialogWnd options_dlg_;
    ui::HashDialogWnd    hash_dlg_;
};

// ============================================================================
// QTDesktopToolBand — Taskbar/Desktop Quick Menu DeskBand (CLSID_QTDesktopTool)
// ============================================================================
class QTDesktopToolBand : public BandObjectBase {
public:
    QTDesktopToolBand();
    ~QTDesktopToolBand() override;

protected:
    HWND OnCreateBandWindow(HWND parent) override;
    void OnDestroyBandWindow() override;
    int  GetDesiredHeight() const override { return 28; }
    int  GetMinWidth() const override { return 48; }

private:
    static LRESULT CALLBACK DesktopWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void ShowQuickMenu(POINT screen_pt);
    HWND tool_hwnd_ = nullptr;
};

// ============================================================================
// QTAutoLoaderBHO — Explorer Browser Helper Object (CLSID_QTAutoLoader)
// ============================================================================
class QTAutoLoaderBHO : public IObjectWithSite {
public:
    QTAutoLoaderBHO();
    ~QTAutoLoaderBHO();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE SetSite(IUnknown* pUnkSite) override;
    HRESULT STDMETHODCALLTYPE GetSite(REFIID riid, void** ppvSite) override;

private:
    volatile LONG    ref_count_ = 1;
    ComPtr<IUnknown> site_;
};

// ============================================================================
// QTContextMenuExt — Folder Background Context Menu (CLSID_QTContextMenu)
// ============================================================================
class QTContextMenuExt : public IShellExtInit, public IContextMenu {
public:
    QTContextMenuExt();
    ~QTContextMenuExt();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IShellExtInit
    HRESULT STDMETHODCALLTYPE Initialize(PCIDLIST_ABSOLUTE pidlFolder,
                                         IDataObject* pdtobj, HKEY hkeyProgID) override;

    // IContextMenu
    HRESULT STDMETHODCALLTYPE QueryContextMenu(HMENU hmenu, UINT indexMenu,
                                               UINT idCmdFirst, UINT idCmdLast, UINT uFlags) override;
    HRESULT STDMETHODCALLTYPE InvokeCommand(CMINVOKECOMMANDINFO* pici) override;
    HRESULT STDMETHODCALLTYPE GetCommandString(UINT_PTR idCmd, UINT uType,
                                               UINT* pReserved, CHAR* pszName, UINT cchMax) override;

private:
    volatile LONG        ref_count_ = 1;
    std::wstring         folder_path_;
    ui::OptionsDialogWnd options_dlg_;
};

} // namespace qt
