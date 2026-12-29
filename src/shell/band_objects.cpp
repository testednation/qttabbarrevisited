// QTTabBar Native COM Band Objects, AutoLoader BHO & ContextMenu Implementation

#include "band_objects.h"
#include "hook_engine.h"
#include "instance_manager.h"
#include "plugin_host.h"
#include "qt/qt_config.h"
#include "qt/qt_groups.h"
#include "qt/qt_apps.h"
#include "qt/qt_log.h"
#include "qt/qt_version.h"
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <cstring>

namespace qt {

// ============================================================================
// BandObjectBase
// ============================================================================
BandObjectBase::BandObjectBase(REFCLSID clsid, const wchar_t* title)
    : clsid_(clsid), title_(title ? title : L"QTTabBar") {
    DllAddRef();
}

BandObjectBase::~BandObjectBase() {
    DllRelease();
}

HRESULT STDMETHODCALLTYPE BandObjectBase::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_IOleWindow) ||
        IsEqualIID(riid, IID_IDockingWindow) ||
        IsEqualIID(riid, IID_IDeskBand) ||
        IsEqualIID(riid, IID_IDeskBand2)) {
        *ppv = static_cast<IDeskBand2*>(this);
    } else if (IsEqualIID(riid, IID_IObjectWithSite)) {
        *ppv = static_cast<IObjectWithSite*>(this);
    } else if (IsEqualIID(riid, IID_IInputObject)) {
        *ppv = static_cast<IInputObject*>(this);
    } else if (IsEqualIID(riid, IID_IPersist) || IsEqualIID(riid, IID_IPersistStream)) {
        *ppv = static_cast<IPersistStream*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE BandObjectBase::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
}

ULONG STDMETHODCALLTYPE BandObjectBase::Release() {
    ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
    if (c == 0) delete this;
    return c;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::GetWindow(HWND* phwnd) {
    if (!phwnd) return E_POINTER;
    *phwnd = band_hwnd_;
    return band_hwnd_ ? S_OK : E_FAIL;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::ContextSensitiveHelp(BOOL) {
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::ShowDW(BOOL fShow) {
    if (band_hwnd_) {
        ShowWindow(band_hwnd_, fShow ? SW_SHOW : SW_HIDE);
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::CloseDW(DWORD) {
    if (band_hwnd_) {
        ShowWindow(band_hwnd_, SW_HIDE);
        InstanceManager::Instance().UnregisterBandHwnd(band_hwnd_);
        OnDestroyBandWindow();
        band_hwnd_ = nullptr;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::ResizeBorderDW(LPCRECT, IUnknown*, BOOL) {
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::GetBandInfo(DWORD dwBandID, DWORD, DESKBANDINFO* pdbi) {
    if (!pdbi) return E_INVALIDARG;
    band_id_ = dwBandID;
    int h = GetDesiredHeight();
    int minW = GetMinWidth();

    if (pdbi->dwMask & DBIM_MINSIZE) {
        pdbi->ptMinSize.x = minW;
        pdbi->ptMinSize.y = h;
    }
    if (pdbi->dwMask & DBIM_MAXSIZE) {
        pdbi->ptMaxSize.x = -1;
        pdbi->ptMaxSize.y = h * 4;
    }
    if (pdbi->dwMask & DBIM_INTEGRAL) {
        pdbi->ptIntegral.x = 1;
        pdbi->ptIntegral.y = 1;
    }
    if (pdbi->dwMask & DBIM_ACTUAL) {
        pdbi->ptActual.x = 400;
        pdbi->ptActual.y = h;
    }
    if (pdbi->dwMask & DBIM_TITLE) {
        wcsncpy(pdbi->wszTitle, title_.c_str(), 255);
        pdbi->wszTitle[255] = L'\0';
    }
    if (pdbi->dwMask & DBIM_MODEFLAGS) {
        pdbi->dwModeFlags = DBIMF_NORMAL | DBIMF_VARIABLEHEIGHT | DBIMF_USECHEVRON;
    }
    if (pdbi->dwMask & DBIM_BKCOLOR) {
        pdbi->dwMask &= ~DBIM_BKCOLOR;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::CanRenderComposited(BOOL* pfCanRenderComposited) {
    if (!pfCanRenderComposited) return E_POINTER;
    *pfCanRenderComposited = TRUE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::SetCompositionState(BOOL fCompositionEnabled) {
    composition_ = fCompositionEnabled;
    if (band_hwnd_) InvalidateRect(band_hwnd_, nullptr, FALSE);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::GetCompositionState(BOOL* pfCompositionEnabled) {
    if (!pfCompositionEnabled) return E_POINTER;
    *pfCompositionEnabled = composition_;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::SetSite(IUnknown* pUnkSite) {
    if (site_) {
        OnSiteDetached();
        CloseDW(0);
        browser_.Detach();
        input_site_.Reset();
        site_.Reset();
        parent_hwnd_ = nullptr;
    }

    if (!pUnkSite) return S_OK;

    site_ = ComPtr<IUnknown>(pUnkSite, true);
    input_site_.QueryFrom(pUnkSite, IID_IInputObjectSite);

    ComPtr<IOleWindow> oleWin;
    if (oleWin.QueryFrom(pUnkSite, IID_IOleWindow)) {
        oleWin->GetWindow(&parent_hwnd_);
    }

    browser_.AttachFromSite(pUnkSite);

    // Ensure core services & settings are loaded
    LoadConfigFromRegistry(GetConfig());
    GroupsManager::Instance().LoadFromRegistry();
    AppsManager::Instance().LoadFromRegistry();
    InstanceManager::Instance().Start(GetDllModule());

    if (parent_hwnd_) {
        band_hwnd_ = OnCreateBandWindow(parent_hwnd_);
        if (band_hwnd_) {
            InstanceManager::Instance().RegisterBandHwnd(band_hwnd_);
        }
    }
    OnSiteAttached();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::GetSite(REFIID riid, void** ppvSite) {
    if (!ppvSite) return E_POINTER;
    *ppvSite = nullptr;
    if (!site_) return E_FAIL;
    return site_->QueryInterface(riid, ppvSite);
}

HRESULT STDMETHODCALLTYPE BandObjectBase::UIActivateIO(BOOL fActivate, MSG*) {
    if (fActivate && band_hwnd_) SetFocus(band_hwnd_);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::HasFocusIO() {
    HWND focus = GetFocus();
    return (band_hwnd_ && (focus == band_hwnd_ || IsChild(band_hwnd_, focus))) ? S_OK : S_FALSE;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::TranslateAcceleratorIO(MSG*) {
    return S_FALSE;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::GetClassID(CLSID* pClassID) {
    if (!pClassID) return E_POINTER;
    *pClassID = clsid_;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE BandObjectBase::IsDirty() { return S_FALSE; }
HRESULT STDMETHODCALLTYPE BandObjectBase::Load(IStream*) { return S_OK; }
HRESULT STDMETHODCALLTYPE BandObjectBase::Save(IStream*, BOOL) { return S_OK; }
HRESULT STDMETHODCALLTYPE BandObjectBase::GetSizeMax(ULARGE_INTEGER* pcbSize) {
    if (!pcbSize) return E_POINTER;
    pcbSize->QuadPart = 0;
    return S_OK;
}

// ============================================================================
// QTTabBarBand
// ============================================================================
QTTabBarBand::QTTabBarBand()
    : BandObjectBase(CLSID_QTTabBar, L"QTTabBar") {}

QTTabBarBand::~QTTabBarBand() {
    DetachExplorerViewSubclass();
}

HWND QTTabBarBand::OnCreateBandWindow(HWND parent) {
    RECT prc{};
    GetClientRect(parent, &prc);
    int w = std::max<int>(400, prc.right - prc.left);
    int h = GetDesiredHeight();

    if (!strip_.Create(parent, GetDllModule(), 0, 0, w, h)) return nullptr;
    strip_.SetDarkMode(ui::IsSystemDarkMode());
    strip_.SetModel(&model_);

    strip_.on_tab_activated = [this](size_t idx) {
        if (const TabEntry* t = model_.TabAt(idx)) {
            browser_.NavigateToPath(t->path);
            PluginHost::Instance().NotifyEvent(QT_EVENT_TAB_CHANGED, t->path);
        }
    };
    strip_.on_open_new_tab = [this](const std::wstring& path) {
        const auto& cfg = GetConfig();
        size_t idx = model_.OpenTab(path, cfg.tabs.new_tab_position,
                                    cfg.tabs.activate_new_tab, cfg.tabs.never_open_same);
        model_.UpdateAmbiguousTitles(cfg.tabs.rename_ambiguous_tabs, cfg.tabs.show_drive_letters);
        strip_.Refresh();
        if (cfg.tabs.activate_new_tab) {
            if (const TabEntry* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
        }
    };
    strip_.on_action = [this](BindAction act, int tab_idx) {
        ExecuteBindAction(act, tab_idx);
    };

    return strip_.Hwnd();
}

void QTTabBarBand::OnDestroyBandWindow() {
    DetachExplorerViewSubclass();
    preview_.Hide();
    sdt_.Hide();
    switcher_.Cancel();
    strip_.Destroy();
}

int QTTabBarBand::GetDesiredHeight() const {
    return strip_.DesiredHeight(800);
}

void QTTabBarBand::OnSiteAttached() {
    HookCallbacks cb{};
    HookEngine::Instance().Initialize(cb);
    if (browser_.RawBrowser()) {
        HookEngine::Instance().InstallShellBrowserHooks(browser_.RawBrowser());
    }

    // Seed initial tab from current Explorer folder
    std::wstring cur = browser_.GetCurrentPath();
    if (cur.empty()) cur = GetConfig().window.default_location;
    model_.OpenTab(cur, TabPos::Rightmost, true, false, false);
    model_.UpdateAmbiguousTitles(GetConfig().tabs.rename_ambiguous_tabs,
                                 GetConfig().tabs.show_drive_letters);
    strip_.Refresh();

    AttachExplorerViewSubclass();
}

void QTTabBarBand::OnSiteDetached() {
    DetachExplorerViewSubclass();
}

void QTTabBarBand::AttachExplorerViewSubclass() {
    HWND view = browser_.ActiveViewHwnd();
    if (!view) return;
    // Find DirectUIHWND or SysListView32 child
    HWND inner = FindWindowExW(view, nullptr, L"DirectUIHWND", nullptr);
    if (!inner) inner = FindWindowExW(view, nullptr, L"SysListView32", nullptr);
    if (!inner) inner = view;
    if (inner == subclassed_view_) return;
    DetachExplorerViewSubclass();
    if (SetWindowSubclass(inner, &ExplorerViewSubclassProc, 0x515401, reinterpret_cast<DWORD_PTR>(this))) {
        subclassed_view_ = inner;
    }
}

void QTTabBarBand::DetachExplorerViewSubclass() {
    if (subclassed_view_) {
        RemoveWindowSubclass(subclassed_view_, &ExplorerViewSubclassProc, 0x515401);
        subclassed_view_ = nullptr;
    }
}

LRESULT CALLBACK QTTabBarBand::ExplorerViewSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                        UINT_PTR, DWORD_PTR dwRefData) {
    auto* self = reinterpret_cast<QTTabBarBand*>(dwRefData);
    if (self) {
        const auto& cfg = GetConfig();
        if (msg == WM_LBUTTONDBLCLK) {
            // Double-click empty area -> Up One Level (or Ctrl+DoubleClick -> Terminal)
            auto sel = self->browser_.GetSelection();
            if (sel.all.empty()) {
                MouseChord chord = MouseChord::Double;
                if (GetKeyState(VK_CONTROL) & 0x8000) chord = chord | MouseChord::Ctrl;
                if (GetKeyState(VK_SHIFT) & 0x8000)   chord = chord | MouseChord::Shift;
                BindAction act = cfg.mouse.Lookup(MouseTarget::ExplorerBackground, chord);
                if (act != BindAction::Nothing) {
                    self->ExecuteBindAction(act, -1);
                    return 0;
                }
            }
        } else if (msg == WM_MBUTTONUP) {
            auto sel = self->browser_.GetSelection();
            if (!sel.dirs.empty()) {
                bool bg = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                for (const auto& d : sel.dirs) {
                    self->model_.OpenTab(d, cfg.tabs.new_tab_position, !bg, cfg.tabs.never_open_same);
                }
                self->strip_.Refresh();
                return 0;
            }
        } else if (msg == WM_KEYDOWN && wp == VK_BACK && cfg.tweaks.backspace_up_level) {
            self->ExecuteBindAction(BindAction::UpOneLevel, -1);
            return 0;
        } else if (msg == WM_MOUSEWHEEL && cfg.tweaks.horizontal_scroll &&
                   (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT)) {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            SendMessageW(hwnd, WM_HSCROLL, (delta > 0) ? SB_LINELEFT : SB_LINERIGHT, 0);
            return 0;
        } else if (msg == WM_NCDESTROY) {
            self->subclassed_view_ = nullptr;
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void QTTabBarBand::ExecuteBindAction(BindAction action, int tab_idx) {
    size_t idx = (tab_idx >= 0) ? static_cast<size_t>(tab_idx) : model_.ActiveIndex();
    const auto& cfg = GetConfig();

    switch (action) {
        case BindAction::GoBack:
            if (model_.GoBack(idx)) {
                if (auto* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::GoForward:
            if (model_.GoForward(idx)) {
                if (auto* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::GoFirst:
            if (model_.GoFirst(idx)) {
                if (auto* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::GoLast:
            if (model_.GoLast(idx)) {
                if (auto* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::NextTab:
            if (model_.ActivateNext()) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::PreviousTab:
            if (model_.ActivatePrevious()) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::FirstTab:
            if (model_.ActivateFirst()) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::LastTab:
            if (model_.ActivateLast()) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::SwitchToLastActivated:
            if (model_.SwitchToLastActivated()) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::NewTab: {
            size_t ni = model_.OpenTab(cfg.window.default_location, cfg.tabs.new_tab_position,
                                       cfg.tabs.activate_new_tab, cfg.tabs.never_open_same);
            if (cfg.tabs.activate_new_tab) {
                if (auto* t = model_.TabAt(ni)) browser_.NavigateToPath(t->path);
            }
            break;
        }
        case BindAction::NewWindow:
            browser_.OpenInNewWindow(browser_.GetCurrentPath());
            break;
        case BindAction::CloseCurrent:
        case BindAction::CloseTab:
            if (model_.CloseTab(idx, cfg.tabs.next_after_closed)) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::CloseAllButCurrent:
        case BindAction::CloseAllButThis:
            model_.CloseAllBut(idx);
            break;
        case BindAction::CloseLeft:
        case BindAction::CloseLeftTab:
            model_.CloseLeft(idx);
            break;
        case BindAction::CloseRight:
        case BindAction::CloseRightTab:
            model_.CloseRight(idx);
            break;
        case BindAction::RestoreLastClosed:
            if (model_.RestoreLastClosed(cfg.tabs.new_tab_position)) {
                if (auto* t = model_.ActiveTab()) browser_.NavigateToPath(t->path);
            }
            break;
        case BindAction::CloneCurrent:
        case BindAction::CloneTab:
            model_.CloneTab(idx, true);
            break;
        case BindAction::TearOffCurrent:
        case BindAction::TearOffTab:
            if (auto* t = model_.TabAt(idx)) {
                std::wstring p = t->path;
                if (model_.Count() > 1 && model_.CloseTab(idx, cfg.tabs.next_after_closed)) {
                    browser_.OpenInNewWindow(p);
                }
            }
            break;
        case BindAction::LockCurrent:
        case BindAction::LockTab:
            model_.ToggleLock(idx);
            break;
        case BindAction::LockAll:
            model_.SetAllLocked(true);
            break;
        case BindAction::UpOneLevel:
        case BindAction::UpOneLevelTab:
            if (model_.GoUpOneLevel(idx)) {
                if (auto* t = model_.TabAt(idx)) browser_.NavigateToPath(t->path);
            } else {
                browser_.GoUpOneLevel();
            }
            break;
        case BindAction::Refresh:
            browser_.Refresh();
            break;
        case BindAction::OpenCmd:
            browser_.OpenTerminalHere();
            break;
        case BindAction::NewFile:
            browser_.CreateNewTextFile();
            break;
        case BindAction::NewFolder:
            browser_.CreateNewFolder();
            break;
        case BindAction::CopyTabPath:
        case BindAction::CopyCurrentFolderPath:
            if (auto* t = model_.TabAt(idx)) {
                ShellBrowserController::CopyTextToClipboard(band_hwnd_, t->path);
            }
            break;
        case BindAction::CopyCurrentFolderName:
            if (auto* t = model_.TabAt(idx)) {
                ShellBrowserController::CopyTextToClipboard(band_hwnd_, t->EffectiveTitle());
            }
            break;
        case BindAction::CopySelectedPaths: {
            auto sel = browser_.GetSelection();
            std::wstring joined;
            for (const auto& p : sel.all) {
                if (!joined.empty()) joined += L"\r\n";
                joined += p;
            }
            if (!joined.empty()) ShellBrowserController::CopyTextToClipboard(band_hwnd_, joined);
            break;
        }
        case BindAction::ChecksumSelected:
        case BindAction::ChecksumItem: {
            auto sel = browser_.GetSelection();
            hash_dlg_.Show(GetDllModule(), browser_.ExplorerHwnd(), sel.files, ui::IsSystemDarkMode());
            break;
        }
        case BindAction::ToggleTopMost:
            browser_.ToggleTopMost();
            break;
        case BindAction::SortTabsByName:
            model_.SortByName();
            break;
        case BindAction::SortTabsByPath:
            model_.SortByPath();
            break;
        case BindAction::SortTabsByActive:
            model_.SortByLastActivated();
            break;
        case BindAction::ShowOptions:
            options_dlg_.Show(GetDllModule(), browser_.ExplorerHwnd(), ui::IsSystemDarkMode(), [this]() {
                strip_.SetDarkMode(ui::IsSystemDarkMode());
                strip_.Refresh();
            });
            break;
        default:
            break;
    }

    model_.UpdateAmbiguousTitles(cfg.tabs.rename_ambiguous_tabs, cfg.tabs.show_drive_letters);
    strip_.Refresh();
}

// ============================================================================
// QTButtonBarBand
// ============================================================================
QTButtonBarBand::QTButtonBarBand()
    : BandObjectBase(CLSID_QTButtonBar, L"QT ButtonBar") {}

QTButtonBarBand::~QTButtonBarBand() = default;

HWND QTButtonBarBand::OnCreateBandWindow(HWND parent) {
    RECT prc{};
    GetClientRect(parent, &prc);
    int w = std::max<int>(500, prc.right - prc.left);
    if (!bar_.Create(parent, GetDllModule(), 0, 0, w, bar_.DesiredHeight())) return nullptr;
    bar_.SetDarkMode(ui::IsSystemDarkMode());
    bar_.on_button_click = [this](int32_t id, POINT pt) { HandleButtonClick(id, pt); };
    return bar_.Hwnd();
}

void QTButtonBarBand::OnDestroyBandWindow() {
    bar_.Destroy();
}

int QTButtonBarBand::GetDesiredHeight() const {
    return bar_.DesiredHeight();
}

void QTButtonBarBand::OnSiteAttached() {
    bar_.Refresh();
}

void QTButtonBarBand::HandleButtonClick(int32_t button_id, POINT popup_pt) {
    switch (button_id) {
        case BII_GOUPONELEVEL:         browser_.GoUpOneLevel(); break;
        case BII_REFRESH_SHELLBROWSER: browser_.Refresh(); break;
        case BII_NEWWINDOW:            browser_.OpenInNewWindow(browser_.GetCurrentPath()); break;
        case BII_TOPMOST:
            browser_.ToggleTopMost();
            bar_.SetTopMostState(browser_.IsTopMost());
            break;
        case BII_WINDOWOPACITY: {
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 100, L"100% (Opaque)");
            AppendMenuW(m, MF_STRING, 90,  L"90%");
            AppendMenuW(m, MF_STRING, 80,  L"80%");
            AppendMenuW(m, MF_STRING, 70,  L"70%");
            UINT pct = TrackPopupMenu(m, TPM_RETURNCMD, popup_pt.x, popup_pt.y, 0, band_hwnd_, nullptr);
            DestroyMenu(m);
            if (pct >= 50 && pct <= 100) {
                browser_.SetOpacity(static_cast<BYTE>((pct * 255) / 100));
            }
            break;
        }
        case BII_MISCTOOL: {
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 1, L"Copy Current Folder Path");
            AppendMenuW(m, MF_STRING, 2, L"Copy Selected File Paths");
            AppendMenuW(m, MF_STRING, 3, L"Compute File Hashes (MD5/SHA-256)...");
            AppendMenuW(m, MF_STRING, 4, L"Open Terminal Here");
            UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD, popup_pt.x, popup_pt.y, 0, band_hwnd_, nullptr);
            DestroyMenu(m);
            if (cmd == 1) {
                ShellBrowserController::CopyTextToClipboard(band_hwnd_, browser_.GetCurrentPath());
            } else if (cmd == 2) {
                auto sel = browser_.GetSelection();
                std::wstring joined;
                for (const auto& p : sel.all) {
                    if (!joined.empty()) joined += L"\r\n";
                    joined += p;
                }
                if (!joined.empty()) ShellBrowserController::CopyTextToClipboard(band_hwnd_, joined);
            } else if (cmd == 3) {
                auto sel = browser_.GetSelection();
                hash_dlg_.Show(GetDllModule(), browser_.ExplorerHwnd(), sel.files, ui::IsSystemDarkMode());
            } else if (cmd == 4) {
                browser_.OpenTerminalHere();
            }
            break;
        }
        case BII_OPTION:
            options_dlg_.Show(GetDllModule(), browser_.ExplorerHwnd(), ui::IsSystemDarkMode());
            break;
        default:
            break;
    }
}

// ============================================================================
// QTDesktopToolBand
// ============================================================================
QTDesktopToolBand::QTDesktopToolBand()
    : BandObjectBase(CLSID_QTDesktopTool, L"QT Tab Desktop Tool") {}

QTDesktopToolBand::~QTDesktopToolBand() = default;

HWND QTDesktopToolBand::OnCreateBandWindow(HWND parent) {
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &DesktopWndProc;
    wc.hInstance     = GetDllModule();
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = ipc::kDesktopToolClass;
    RegisterClassExW(&wc);

    tool_hwnd_ = CreateWindowExW(0, ipc::kDesktopToolClass, L"QT",
                                 WS_CHILD | WS_VISIBLE, 0, 0, 64, 28,
                                 parent, nullptr, GetDllModule(), this);
    return tool_hwnd_;
}

void QTDesktopToolBand::OnDestroyBandWindow() {
    if (tool_hwnd_) {
        DestroyWindow(tool_hwnd_);
        tool_hwnd_ = nullptr;
    }
}

void QTDesktopToolBand::ShowQuickMenu(POINT screen_pt) {
    HMENU m = CreatePopupMenu();
    const auto& groups = GroupsManager::Instance().Groups();
    UINT id = 50000;
    if (!groups.empty()) {
        for (const auto& g : groups) {
            AppendMenuW(m, MF_STRING, id++, (L"[Group] " + g.name).c_str());
        }
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    }
    const auto& apps = AppsManager::Instance().Apps();
    UINT app_base = 51000;
    for (size_t i = 0; i < apps.size(); ++i) {
        if (!apps[i].IsFolder()) {
            AppendMenuW(m, MF_STRING, app_base + static_cast<UINT>(i), apps[i].name.c_str());
        }
    }
    if (GetMenuItemCount(m) == 0) {
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"QTTabBar Quick Menu (No Groups/Apps)");
    }
    UINT chosen = TrackPopupMenu(m, TPM_RETURNCMD, screen_pt.x, screen_pt.y, 0, tool_hwnd_, nullptr);
    DestroyMenu(m);
    if (chosen >= app_base && chosen < app_base + apps.size()) {
        AppExecContext ctx;
        AppsManager::Execute(apps[chosen - app_base], ctx, tool_hwnd_);
    }
}

LRESULT CALLBACK QTDesktopToolBand::DesktopWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    QTDesktopToolBand* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<QTDesktopToolBand*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<QTDesktopToolBand*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self && msg == WM_LBUTTONUP) {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ClientToScreen(hwnd, &pt);
        self->ShowQuickMenu(pt);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ============================================================================
// QTAutoLoaderBHO (Windows 10/11 Explorer auto-attach BHO)
// ============================================================================
QTAutoLoaderBHO::QTAutoLoaderBHO() { DllAddRef(); }
QTAutoLoaderBHO::~QTAutoLoaderBHO() { DllRelease(); }

HRESULT STDMETHODCALLTYPE QTAutoLoaderBHO::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IObjectWithSite)) {
        *ppv = static_cast<IObjectWithSite*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE QTAutoLoaderBHO::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
}

ULONG STDMETHODCALLTYPE QTAutoLoaderBHO::Release() {
    ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
    if (c == 0) delete this;
    return c;
}

HRESULT STDMETHODCALLTYPE QTAutoLoaderBHO::SetSite(IUnknown* pUnkSite) {
    site_.Reset();
    if (!pUnkSite) return S_OK;

    // Never load into Internet Explorer
    wchar_t exe[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH)) {
        std::wstring low = ToLowerW(exe);
        if (low.find(L"iexplore.exe") != std::wstring::npos) return S_OK;
    }

    site_ = ComPtr<IUnknown>(pUnkSite, true);
    LoadConfigFromRegistry(GetConfig());
    InstanceManager::Instance().Start(GetDllModule());

    if (GetConfig().window.auto_enable_experimental) {
        HookCallbacks cb{};
        HookEngine::Instance().Initialize(cb);
        ComPtr<IServiceProvider> sp;
        if (sp.QueryFrom(pUnkSite, IID_IServiceProvider)) {
            ComPtr<IShellBrowser> psb;
            if (SUCCEEDED(sp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser,
                                           reinterpret_cast<void**>(psb.Put()))) && psb) {
                HookEngine::Instance().InstallShellBrowserHooks(psb.Get());
            }
        }
        LogInfo(L"QTAutoLoaderBHO attached to Explorer window");
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE QTAutoLoaderBHO::GetSite(REFIID riid, void** ppvSite) {
    if (!ppvSite) return E_POINTER;
    *ppvSite = nullptr;
    return site_ ? site_->QueryInterface(riid, ppvSite) : E_FAIL;
}

// ============================================================================
// QTContextMenuExt ("QTTabBar Options" on folder background right-click)
// ============================================================================
QTContextMenuExt::QTContextMenuExt() { DllAddRef(); }
QTContextMenuExt::~QTContextMenuExt() { DllRelease(); }

HRESULT STDMETHODCALLTYPE QTContextMenuExt::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IShellExtInit)) {
        *ppv = static_cast<IShellExtInit*>(this);
    } else if (IsEqualIID(riid, IID_IContextMenu)) {
        *ppv = static_cast<IContextMenu*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE QTContextMenuExt::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
}

ULONG STDMETHODCALLTYPE QTContextMenuExt::Release() {
    ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
    if (c == 0) delete this;
    return c;
}

HRESULT STDMETHODCALLTYPE QTContextMenuExt::Initialize(PCIDLIST_ABSOLUTE pidlFolder,
                                                       IDataObject*, HKEY) {
    if (pidlFolder) {
        wchar_t path[MAX_PATH * 2] = {};
        if (SHGetPathFromIDListW(pidlFolder, path)) {
            folder_path_ = path;
        }
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE QTContextMenuExt::QueryContextMenu(HMENU hmenu, UINT indexMenu,
                                                             UINT idCmdFirst, UINT, UINT uFlags) {
    if (uFlags & CMF_DEFAULTONLY) return MAKE_HRESULT(SEVERITY_SUCCESS, 0, 0);
    InsertMenuW(hmenu, indexMenu, MF_BYPOSITION | MF_STRING, idCmdFirst, L"QTTabBar Options");
    return MAKE_HRESULT(SEVERITY_SUCCESS, 0, 1);
}

HRESULT STDMETHODCALLTYPE QTContextMenuExt::InvokeCommand(CMINVOKECOMMANDINFO* pici) {
    if (!pici) return E_INVALIDARG;
    if (HIWORD(pici->lpVerb) != 0) return E_INVALIDARG;
    if (LOWORD(pici->lpVerb) == 0) {
        LoadConfigFromRegistry(GetConfig());
        options_dlg_.Show(GetDllModule(), pici->hwnd, ui::IsSystemDarkMode());
        return S_OK;
    }
    return E_INVALIDARG;
}

HRESULT STDMETHODCALLTYPE QTContextMenuExt::GetCommandString(UINT_PTR idCmd, UINT uType,
                                                             UINT*, CHAR* pszName, UINT cchMax) {
    if (idCmd != 0 || !pszName || cchMax == 0) return E_INVALIDARG;
    if (uType == GCS_HELPTEXTW) {
        wcsncpy(reinterpret_cast<wchar_t*>(pszName), L"Open QTTabBar Native Options", cchMax - 1);
        reinterpret_cast<wchar_t*>(pszName)[cchMax - 1] = L'\0';
        return S_OK;
    }
    return E_NOTIMPL;
}

} // namespace qt
