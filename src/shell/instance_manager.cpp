// QTTabBar Cross-Window & Cross-Process IPC Hub Implementation

#include "instance_manager.h"
#include "qt/qt_config.h"
#include "qt/qt_groups.h"
#include "qt/qt_apps.h"
#include "qt/qt_version.h"
#include <algorithm>

namespace qt {

InstanceManager& InstanceManager::Instance() {
    static InstanceManager inst;
    return inst;
}

InstanceManager::InstanceManager() {
    InitializeCriticalSection(&cs_);
}

InstanceManager::~InstanceManager() {
    Stop();
    DeleteCriticalSection(&cs_);
}

bool InstanceManager::Start(HINSTANCE hinst) {
    if (hub_hwnd_) return true;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &HubWndProc;
    wc.hInstance     = hinst;
    wc.lpszClassName = ipc::kManagerWindowClass;
    RegisterClassExW(&wc);

    hub_hwnd_ = CreateWindowExW(0, ipc::kManagerWindowClass, L"QTTabBarIPC",
                                0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hinst, this);
    return hub_hwnd_ != nullptr;
}

void InstanceManager::Stop() {
    if (hub_hwnd_) {
        DestroyWindow(hub_hwnd_);
        hub_hwnd_ = nullptr;
    }
}

void InstanceManager::RegisterBandHwnd(HWND hwnd) {
    if (!hwnd) return;
    EnterCriticalSection(&cs_);
    if (std::find(local_bands_.begin(), local_bands_.end(), hwnd) == local_bands_.end()) {
        local_bands_.push_back(hwnd);
    }
    LeaveCriticalSection(&cs_);
}

void InstanceManager::UnregisterBandHwnd(HWND hwnd) {
    EnterCriticalSection(&cs_);
    local_bands_.erase(std::remove(local_bands_.begin(), local_bands_.end(), hwnd), local_bands_.end());
    LeaveCriticalSection(&cs_);
}

std::vector<HWND> InstanceManager::LocalBandHwnds() const {
    EnterCriticalSection(const_cast<CRITICAL_SECTION*>(&cs_));
    auto copy = local_bands_;
    LeaveCriticalSection(const_cast<CRITICAL_SECTION*>(&cs_));
    return copy;
}

void InstanceManager::SetCopyDataHandler(CopyDataHandler handler) {
    EnterCriticalSection(&cs_);
    handler_ = std::move(handler);
    LeaveCriticalSection(&cs_);
}

void InstanceManager::BroadcastCopyData(uint32_t code, const std::wstring& payload) {
    COPYDATASTRUCT cds{};
    cds.dwData = code;
    cds.cbData = static_cast<DWORD>((payload.size() + 1) * sizeof(wchar_t));
    cds.lpData = const_cast<wchar_t*>(payload.c_str());

    HWND target = nullptr;
    while ((target = FindWindowExW(HWND_MESSAGE, target, ipc::kManagerWindowClass, nullptr)) != nullptr) {
        if (target == hub_hwnd_) continue;
        DWORD_PTR res = 0;
        SendMessageTimeoutW(target, WM_COPYDATA, reinterpret_cast<WPARAM>(hub_hwnd_),
                            reinterpret_cast<LPARAM>(&cds), SMTO_ABORTIFHUNG, 500, &res);
    }
}

void InstanceManager::BroadcastConfigChanged() {
    BroadcastCopyData(ipc::kCopyDataBroadcastCfg, L"reload");
}

void InstanceManager::BroadcastGroupsChanged() {
    BroadcastCopyData(ipc::kCopyDataGroupsSync, L"reload");
}

void InstanceManager::BroadcastAppsChanged() {
    BroadcastCopyData(ipc::kCopyDataAppsSync, L"reload");
}

bool InstanceManager::SendOpenPathToActiveExplorer(const std::wstring& path) {
    HWND target = FindWindowExW(HWND_MESSAGE, nullptr, ipc::kManagerWindowClass, nullptr);
    if (!target) return false;
    COPYDATASTRUCT cds{};
    cds.dwData = ipc::kCopyDataOpenPath;
    cds.cbData = static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t));
    cds.lpData = const_cast<wchar_t*>(path.c_str());
    DWORD_PTR res = 0;
    return SendMessageTimeoutW(target, WM_COPYDATA, reinterpret_cast<WPARAM>(hub_hwnd_),
                               reinterpret_cast<LPARAM>(&cds), SMTO_ABORTIFHUNG, 1000, &res) != 0;
}

LRESULT CALLBACK InstanceManager::HubWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COPYDATA) {
        const auto* cds = reinterpret_cast<const COPYDATASTRUCT*>(lp);
        if (cds) {
            uint32_t code = static_cast<uint32_t>(cds->dwData);
            std::wstring payload;
            if (cds->lpData && cds->cbData >= sizeof(wchar_t)) {
                payload.assign(reinterpret_cast<const wchar_t*>(cds->lpData),
                               cds->cbData / sizeof(wchar_t) - 1);
            }
            if (code == ipc::kCopyDataBroadcastCfg) {
                LoadConfigFromRegistry(GetConfig());
            } else if (code == ipc::kCopyDataGroupsSync) {
                GroupsManager::Instance().LoadFromRegistry();
            } else if (code == ipc::kCopyDataAppsSync) {
                AppsManager::Instance().LoadFromRegistry();
            }
            auto& mgr = Instance();
            CopyDataHandler cb;
            EnterCriticalSection(&mgr.cs_);
            cb = mgr.handler_;
            LeaveCriticalSection(&mgr.cs_);
            if (cb) cb(code, payload);
            return 1;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace qt
