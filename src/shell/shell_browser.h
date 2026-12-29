// QTTabBar Native Windows Shell Browser Wrapper & Explorer View Controller

#pragma once

#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <exdisp.h>
#include <cstdint>
#include <string>
#include <vector>
#include "com_guids.h"

namespace qt {

// RAII wrapper for PIDLs (replaces managed IDLWrapper.cs)
class PidlWrapper {
public:
    PidlWrapper() = default;
    explicit PidlWrapper(LPITEMIDLIST pidl) : pidl_(pidl) {}
    explicit PidlWrapper(const std::wstring& path);
    ~PidlWrapper() { Reset(); }

    PidlWrapper(const PidlWrapper& o) {
        if (o.pidl_) pidl_ = ILClone(o.pidl_);
    }
    PidlWrapper(PidlWrapper&& o) noexcept : pidl_(o.pidl_) { o.pidl_ = nullptr; }
    PidlWrapper& operator=(const PidlWrapper& o) {
        if (this != &o) {
            Reset();
            if (o.pidl_) pidl_ = ILClone(o.pidl_);
        }
        return *this;
    }
    PidlWrapper& operator=(PidlWrapper&& o) noexcept {
        if (this != &o) {
            Reset();
            pidl_ = o.pidl_;
            o.pidl_ = nullptr;
        }
        return *this;
    }

    void Reset(LPITEMIDLIST p = nullptr) {
        if (pidl_) CoTaskMemFree(pidl_);
        pidl_ = p;
    }

    bool         Valid() const { return pidl_ != nullptr; }
    LPITEMIDLIST Get() const { return pidl_; }
    LPITEMIDLIST* Put() { Reset(); return &pidl_; }

    std::wstring Path() const;
    std::wstring DisplayName() const;

private:
    LPITEMIDLIST pidl_ = nullptr;
};

struct ShellSelection {
    std::vector<std::wstring> files;
    std::vector<std::wstring> dirs;
    std::vector<std::wstring> all;
};

// Native wrapper around Explorer's IShellBrowser / IWebBrowser2 / IFolderView2.
class ShellBrowserController {
public:
    ShellBrowserController() = default;
    ~ShellBrowserController() = default;

    bool AttachFromSite(IUnknown* site);
    bool AttachFromWebBrowser(IWebBrowser2* wb);
    void Detach();

    bool IsAttached() const { return static_cast<bool>(shell_browser_); }
    HWND ExplorerHwnd() const { return explorer_hwnd_; }
    HWND ActiveViewHwnd() const;
    IShellBrowser* RawBrowser() const { return shell_browser_.Get(); }
    IWebBrowser2*  RawWebBrowser() const { return web_browser_.Get(); }

    // Navigation
    std::wstring GetCurrentPath() const;
    bool NavigateToPath(const std::wstring& path, UINT sbsp_flags = SBSP_SAMEBROWSER | SBSP_ABSOLUTE);
    bool NavigateToPidl(PCIDLIST_ABSOLUTE pidl, UINT sbsp_flags = SBSP_SAMEBROWSER | SBSP_ABSOLUTE);
    bool GoUpOneLevel();
    bool Refresh();

    // Selection & File Operations
    ShellSelection GetSelection() const;
    bool CreateNewFolder(const std::wstring& base_name = L"New Folder");
    bool CreateNewTextFile(const std::wstring& base_name = L"New Text Document.txt");
    bool OpenTerminalHere() const;
    bool OpenInNewWindow(const std::wstring& path) const;
    bool ShowProperties(const std::wstring& path) const;

    // Window Tweaks
    bool ToggleTopMost();
    bool SetOpacity(BYTE alpha);
    BYTE GetOpacity() const { return opacity_; }
    bool IsTopMost() const { return topmost_; }

    // Clipboard helpers
    static bool CopyTextToClipboard(HWND owner, const std::wstring& text);

private:
    ComPtr<IShellBrowser> shell_browser_;
    ComPtr<IWebBrowser2>  web_browser_;
    HWND                  explorer_hwnd_ = nullptr;
    bool                  topmost_       = false;
    BYTE                  opacity_       = 255;
};

// Helper: enumerate subdirectories and files of a folder for SubDirTip & preview.
struct DirItemInfo {
    std::wstring name;
    std::wstring full_path;
    bool         is_dir    = false;
    uint64_t     file_size = 0;
};

std::vector<DirItemInfo> EnumerateDirectory(const std::wstring& dir_path,
                                            bool include_files = true,
                                            size_t max_items = 200);

} // namespace qt
