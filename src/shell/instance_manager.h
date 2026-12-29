// QTTabBar Cross-Window & Cross-Process IPC Hub (replaces WCF NamedPipe InstanceManager.cs)
// Uses zero-dependency Win32 HWND_MESSAGE + WM_COPYDATA for instant cross-process sync.

#pragma once

#include <windows.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace qt {

class InstanceManager {
public:
    static InstanceManager& Instance();

    bool Start(HINSTANCE hinst);
    void Stop();

    void RegisterBandHwnd(HWND hwnd);
    void UnregisterBandHwnd(HWND hwnd);
    std::vector<HWND> LocalBandHwnds() const;

    // Broadcast config/groups/apps reload to all running Explorer instances.
    void BroadcastConfigChanged();
    void BroadcastGroupsChanged();
    void BroadcastAppsChanged();

    // Send a path to the active Explorer window to open in a new tab.
    bool SendOpenPathToActiveExplorer(const std::wstring& path);

    // Callback invoked on UI thread when another process broadcasts an event.
    using CopyDataHandler = std::function<void(uint32_t code, const std::wstring& payload)>;
    void SetCopyDataHandler(CopyDataHandler handler);

    HWND HubHwnd() const { return hub_hwnd_; }

private:
    InstanceManager();
    ~InstanceManager();

    void BroadcastCopyData(uint32_t code, const std::wstring& payload);
    static LRESULT CALLBACK HubWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    CRITICAL_SECTION  cs_{};
    HWND              hub_hwnd_ = nullptr;
    std::vector<HWND> local_bands_;
    CopyDataHandler   handler_;
};

} // namespace qt
