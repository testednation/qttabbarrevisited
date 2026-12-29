// QTTabBar Native COM DLL Entry Points & Self-Registration (regsvr32 QTTabBar.dll)

#include <windows.h>
#include <olectl.h>
#include <shlobj.h>
#include <string>
#include "com_guids.h"
#include "band_objects.h"
#include "hook_engine.h"
#include "instance_manager.h"
#include "plugin_host.h"
#include "qt/qt_version.h"
#include "../ui/theme.h"

namespace qt {

namespace {
volatile LONG g_dll_refs = 0;
HMODULE       g_dll_mod  = nullptr;

class QTClassFactory : public IClassFactory {
public:
    explicit QTClassFactory(REFCLSID clsid) : clsid_(clsid) { DllAddRef(); }
    ~QTClassFactory() { DllRelease(); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&ref_));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&ref_));
        if (c == 0) delete this;
        return c;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override {
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!ppv) return E_POINTER;
        *ppv = nullptr;

        IUnknown* obj = nullptr;
        if (IsEqualCLSID(clsid_, CLSID_QTTabBar)) {
            obj = static_cast<IDeskBand2*>(new QTTabBarBand());
        } else if (IsEqualCLSID(clsid_, CLSID_QTButtonBar)) {
            obj = static_cast<IDeskBand2*>(new QTButtonBarBand());
        } else if (IsEqualCLSID(clsid_, CLSID_QTDesktopTool)) {
            obj = static_cast<IDeskBand2*>(new QTDesktopToolBand());
        } else if (IsEqualCLSID(clsid_, CLSID_QTAutoLoader)) {
            obj = static_cast<IObjectWithSite*>(new QTAutoLoaderBHO());
        } else if (IsEqualCLSID(clsid_, CLSID_QTContextMenu)) {
            obj = static_cast<IShellExtInit*>(new QTContextMenuExt());
        } else {
            return CLASS_E_CLASSNOTAVAILABLE;
        }

        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL fLock) override {
        if (fLock) DllAddRef(); else DllRelease();
        return S_OK;
    }

private:
    volatile LONG ref_ = 1;
    CLSID         clsid_{};
};

bool SetRegSz(HKEY root, const std::wstring& subkey, const wchar_t* name, const std::wstring& val) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    LONG rc = RegSetValueExW(k, name, 0, REG_SZ,
                             reinterpret_cast<const BYTE*>(val.c_str()),
                             static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return rc == ERROR_SUCCESS;
}

bool RegisterComClass(const wchar_t* clsid_str, const wchar_t* desc,
                      const std::wstring& dll_path, const wchar_t* catid_str = nullptr) {
    std::wstring base = std::wstring(L"CLSID\\") + clsid_str;
    if (!SetRegSz(HKEY_CLASSES_ROOT, base, nullptr, desc)) return false;
    if (!SetRegSz(HKEY_CLASSES_ROOT, base + L"\\InprocServer32", nullptr, dll_path)) return false;
    if (!SetRegSz(HKEY_CLASSES_ROOT, base + L"\\InprocServer32", L"ThreadingModel", L"Apartment")) return false;
    if (catid_str) {
        SetRegSz(HKEY_CLASSES_ROOT, base + L"\\Implemented Categories\\" + catid_str, nullptr, L"");
    }
    return true;
}

void UnregisterComClass(const wchar_t* clsid_str) {
    std::wstring base = std::wstring(L"CLSID\\") + clsid_str;
    RegDeleteTreeW(HKEY_CLASSES_ROOT, base.c_str());
}

} // namespace

void DllAddRef()  { InterlockedIncrement(&g_dll_refs); }
void DllRelease() { InterlockedDecrement(&g_dll_refs); }
LONG DllRefCount(){ return InterlockedCompareExchange(&g_dll_refs, 0, 0); }
HMODULE GetDllModule() { return g_dll_mod; }

} // namespace qt

extern "C" {

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        qt::g_dll_mod = hinst;
        DisableThreadLibraryCalls(hinst);
    } else if (reason == DLL_PROCESS_DETACH) {
        qt::PluginHost::Instance().UnloadAll();
        qt::InstanceManager::Instance().Stop();
        qt::HookEngine::Instance().Shutdown();
        qt::ui::ShutdownGdiPlus();
    }
    return TRUE;
}

STDAPI DllCanUnloadNow() {
    return (qt::DllRefCount() == 0) ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualCLSID(rclsid, qt::CLSID_QTTabBar) ||
        IsEqualCLSID(rclsid, qt::CLSID_QTButtonBar) ||
        IsEqualCLSID(rclsid, qt::CLSID_QTDesktopTool) ||
        IsEqualCLSID(rclsid, qt::CLSID_QTAutoLoader) ||
        IsEqualCLSID(rclsid, qt::CLSID_QTContextMenu)) {
        auto* factory = new qt::QTClassFactory(rclsid);
        HRESULT hr = factory->QueryInterface(riid, ppv);
        factory->Release();
        return hr;
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

STDAPI DllRegisterServer() {
    wchar_t dll_path[MAX_PATH * 2] = {};
    if (!GetModuleFileNameW(qt::GetDllModule(), dll_path, MAX_PATH * 2)) {
        return E_FAIL;
    }
    std::wstring path(dll_path);

    // CATID_CommBand = {00021494-0000-0000-C000-000000000046}
    // CATID_DeskBand = {00021492-0000-0000-C000-000000000046}
    const wchar_t* kCatCommBand = L"{00021494-0000-0000-C000-000000000046}";
    const wchar_t* kCatDeskBand = L"{00021492-0000-0000-C000-000000000046}";

    bool ok = true;
    ok &= qt::RegisterComClass(qt::clsid_str::kTabBar,      L"QTTabBar",                    path, kCatCommBand);
    ok &= qt::RegisterComClass(qt::clsid_str::kButtonBar,   L"QT ButtonBar",                path, kCatCommBand);
    ok &= qt::RegisterComClass(qt::clsid_str::kDesktopTool, L"QT Tab Desktop Tool",         path, kCatDeskBand);
    ok &= qt::RegisterComClass(qt::clsid_str::kAutoLoader,  L"QTTabBar AutoLoader",         path, nullptr);
    ok &= qt::RegisterComClass(qt::clsid_str::kContextMenu, L"QTTabBar Options ContextMenu",path, nullptr);

    // Explorer Toolbar registry keys
    qt::SetRegSz(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Internet Explorer\\Toolbar",
                 qt::clsid_str::kTabBar, L"QTTabBar");
    qt::SetRegSz(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Internet Explorer\\Toolbar",
                 qt::clsid_str::kButtonBar, L"QT ButtonBar");

    // BHO registration for Windows 10/11 AutoLoader
    qt::SetRegSz(HKEY_LOCAL_MACHINE, std::wstring(qt::reg::kBhoKey) + qt::clsid_str::kAutoLoader,
                 nullptr, L"QTTabBar AutoLoader");

    // Folder Background Context Menu handler ("QTTabBar Options")
    qt::SetRegSz(HKEY_CLASSES_ROOT, qt::reg::kCtxMenuBgKey, nullptr, qt::clsid_str::kContextMenu);

    // Approved shell extensions
    qt::SetRegSz(HKEY_LOCAL_MACHINE,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved",
                 qt::clsid_str::kTabBar, L"QTTabBar");
    qt::SetRegSz(HKEY_LOCAL_MACHINE,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved",
                 qt::clsid_str::kButtonBar, L"QT ButtonBar");
    qt::SetRegSz(HKEY_LOCAL_MACHINE,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved",
                 qt::clsid_str::kContextMenu, L"QTTabBar Options ContextMenu");

    return ok ? S_OK : E_ACCESSDENIED;
}

STDAPI DllUnregisterServer() {
    qt::UnregisterComClass(qt::clsid_str::kTabBar);
    qt::UnregisterComClass(qt::clsid_str::kButtonBar);
    qt::UnregisterComClass(qt::clsid_str::kDesktopTool);
    qt::UnregisterComClass(qt::clsid_str::kAutoLoader);
    qt::UnregisterComClass(qt::clsid_str::kContextMenu);

    RegDeleteTreeW(HKEY_CLASSES_ROOT, qt::reg::kCtxMenuBgKey);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE,
                   (std::wstring(qt::reg::kBhoKey) + qt::clsid_str::kAutoLoader).c_str());

    HKEY hTb = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Internet Explorer\\Toolbar",
                      0, KEY_WRITE, &hTb) == ERROR_SUCCESS) {
        RegDeleteValueW(hTb, qt::clsid_str::kTabBar);
        RegDeleteValueW(hTb, qt::clsid_str::kButtonBar);
        RegCloseKey(hTb);
    }
    return S_OK;
}

} // extern "C"
