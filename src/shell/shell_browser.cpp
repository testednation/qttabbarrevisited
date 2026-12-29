// QTTabBar Native Windows Shell Browser Wrapper Implementation

#include "shell_browser.h"
#include "qt/qt_log.h"
#include "qt/qt_tab_model.h"
#include <shlwapi.h>
#include <shellapi.h>
#include <algorithm>

namespace qt {

// ============================================================================
// PidlWrapper
// ============================================================================
PidlWrapper::PidlWrapper(const std::wstring& path) {
    if (path.empty()) return;
    ULONG eaten = 0;
    SFGAOF attrs = 0;
    if (FAILED(SHParseDisplayName(path.c_str(), nullptr, &pidl_, 0, &attrs))) {
        pidl_ = nullptr;
    }
}

std::wstring PidlWrapper::Path() const {
    if (!pidl_) return {};
    wchar_t buf[MAX_PATH * 2] = {};
    if (SHGetPathFromIDListW(pidl_, buf)) {
        return buf;
    }
    // Virtual namespace folder (e.g. This PC, Recycle Bin)
    ComPtr<IShellFolder> psf;
    LPCITEMIDLIST child = nullptr;
    if (SUCCEEDED(SHBindToParent(pidl_, IID_IShellFolder, reinterpret_cast<void**>(psf.Put()), &child))) {
        STRRET sr{};
        if (SUCCEEDED(psf->GetDisplayNameOf(child, SHGDN_FORPARSING, &sr))) {
            if (SUCCEEDED(StrRetToBufW(&sr, child, buf, static_cast<UINT>(sizeof(buf) / sizeof(buf[0]))))) {
                return buf;
            }
        }
    }
    return {};
}

std::wstring PidlWrapper::DisplayName() const {
    if (!pidl_) return {};
    SHFILEINFOW sfi{};
    if (SHGetFileInfoW(reinterpret_cast<LPCWSTR>(pidl_), 0, &sfi, sizeof(sfi),
                       SHGFI_PIDL | SHGFI_DISPLAYNAME)) {
        return sfi.szDisplayName;
    }
    return TabBarModel::ExtractFolderName(Path());
}

// ============================================================================
// ShellBrowserController
// ============================================================================
bool ShellBrowserController::AttachFromSite(IUnknown* site) {
    Detach();
    if (!site) return false;

    ComPtr<IServiceProvider> sp;
    if (!sp.QueryFrom(site, IID_IServiceProvider)) {
        return false;
    }

    // Try SID_STopLevelBrowser -> IShellBrowser
    sp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser,
                     reinterpret_cast<void**>(shell_browser_.Put()));

    // Try SID_SWebBrowserApp -> IWebBrowser2
    sp->QueryService(SID_SWebBrowserApp, IID_IWebBrowser2,
                     reinterpret_cast<void**>(web_browser_.Put()));

    if (web_browser_) {
        SHANDLE_PTR h = 0;
        if (SUCCEEDED(web_browser_->get_HWND(&h)) && h != 0) {
            explorer_hwnd_ = reinterpret_cast<HWND>(h);
        }
    }
    if (!explorer_hwnd_ && shell_browser_) {
        HWND h = nullptr;
        if (SUCCEEDED(shell_browser_->GetWindow(&h)) && h) {
            HWND root = GetAncestor(h, GA_ROOT);
            explorer_hwnd_ = root ? root : h;
        }
    }
    return static_cast<bool>(shell_browser_) || static_cast<bool>(web_browser_);
}

bool ShellBrowserController::AttachFromWebBrowser(IWebBrowser2* wb) {
    Detach();
    if (!wb) return false;
    web_browser_ = ComPtr<IWebBrowser2>(wb, true);
    SHANDLE_PTR h = 0;
    if (SUCCEEDED(wb->get_HWND(&h)) && h != 0) {
        explorer_hwnd_ = reinterpret_cast<HWND>(h);
    }
    ComPtr<IServiceProvider> sp;
    if (sp.QueryFrom(wb, IID_IServiceProvider)) {
        sp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser,
                         reinterpret_cast<void**>(shell_browser_.Put()));
    }
    return true;
}

void ShellBrowserController::Detach() {
    shell_browser_.Reset();
    web_browser_.Reset();
    explorer_hwnd_ = nullptr;
}

HWND ShellBrowserController::ActiveViewHwnd() const {
    if (!shell_browser_) return nullptr;
    ComPtr<IShellView> sv;
    if (FAILED(shell_browser_->QueryActiveShellView(sv.Put())) || !sv) return nullptr;
    HWND hwnd = nullptr;
    sv->GetWindow(&hwnd);
    return hwnd;
}

std::wstring ShellBrowserController::GetCurrentPath() const {
    if (!shell_browser_) return {};
    ComPtr<IShellView> sv;
    if (FAILED(shell_browser_->QueryActiveShellView(sv.Put())) || !sv) return {};
    ComPtr<IFolderView> fv;
    if (!fv.QueryFrom(sv.Get(), IID_IFolderView)) return {};
    ComPtr<IPersistFolder2> pf2;
    if (FAILED(fv->GetFolder(IID_IPersistFolder2, reinterpret_cast<void**>(pf2.Put()))) || !pf2) {
        return {};
    }
    PidlWrapper pidl;
    if (FAILED(pf2->GetCurFolder(pidl.Put()))) return {};
    return pidl.Path();
}

bool ShellBrowserController::NavigateToPath(const std::wstring& path, UINT sbsp_flags) {
    PidlWrapper pidl(path);
    if (!pidl.Valid()) return false;
    return NavigateToPidl(pidl.Get(), sbsp_flags);
}

bool ShellBrowserController::NavigateToPidl(PCIDLIST_ABSOLUTE pidl, UINT sbsp_flags) {
    if (!shell_browser_ || !pidl) return false;
    HRESULT hr = shell_browser_->BrowseObject(pidl, sbsp_flags);
    return SUCCEEDED(hr);
}

bool ShellBrowserController::GoUpOneLevel() {
    if (!shell_browser_) return false;
    HRESULT hr = shell_browser_->BrowseObject(nullptr, SBSP_SAMEBROWSER | SBSP_PARENT);
    if (SUCCEEDED(hr)) return true;
    std::wstring parent = TabBarModel::ExtractParentPath(GetCurrentPath());
    return !parent.empty() && NavigateToPath(parent);
}

bool ShellBrowserController::Refresh() {
    if (!shell_browser_) return false;
    ComPtr<IShellView> sv;
    if (SUCCEEDED(shell_browser_->QueryActiveShellView(sv.Put())) && sv) {
        return SUCCEEDED(sv->Refresh());
    }
    return false;
}

ShellSelection ShellBrowserController::GetSelection() const {
    ShellSelection sel;
    if (!shell_browser_) return sel;

    ComPtr<IShellView> sv;
    if (FAILED(shell_browser_->QueryActiveShellView(sv.Put())) || !sv) return sel;
    ComPtr<IFolderView2> fv2;
    if (!fv2.QueryFrom(sv.Get(), IID_IFolderView2)) return sel;

    ComPtr<IPersistFolder2> pf2;
    if (FAILED(fv2->GetFolder(IID_IPersistFolder2, reinterpret_cast<void**>(pf2.Put()))) || !pf2) {
        return sel;
    }
    PidlWrapper folder_pidl;
    if (FAILED(pf2->GetCurFolder(folder_pidl.Put()))) return sel;

    int count = 0;
    if (FAILED(fv2->ItemCount(SVGIO_SELECTION, &count)) || count <= 0) return sel;

    ComPtr<IEnumIDList> penum;
    if (FAILED(fv2->Items(SVGIO_SELECTION, IID_IEnumIDList, reinterpret_cast<void**>(penum.Put()))) || !penum) {
        return sel;
    }

    PITEMID_CHILD child = nullptr;
    ULONG fetched = 0;
    while (penum->Next(1, &child, &fetched) == S_OK && fetched == 1) {
        LPITEMIDLIST full = ILCombine(folder_pidl.Get(), child);
        CoTaskMemFree(child);
        if (full) {
            PidlWrapper w(full);
            std::wstring p = w.Path();
            if (!p.empty()) {
                sel.all.push_back(p);
                DWORD attr = GetFileAttributesW(p.c_str());
                if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
                    sel.dirs.push_back(p);
                } else {
                    sel.files.push_back(p);
                }
            }
        }
    }
    return sel;
}

bool ShellBrowserController::CreateNewFolder(const std::wstring& base_name) {
    std::wstring cur = GetCurrentPath();
    if (cur.empty()) return false;
    std::wstring target = cur + L"\\" + base_name;
    for (int i = 2; GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES && i < 1000; ++i) {
        target = cur + L"\\" + base_name + L" (" + std::to_wstring(i) + L")";
    }
    if (!CreateDirectoryW(target.c_str(), nullptr)) return false;
    SHChangeNotify(SHCNE_MKDIR, SHCNF_PATHW, target.c_str(), nullptr);
    return true;
}

bool ShellBrowserController::CreateNewTextFile(const std::wstring& base_name) {
    std::wstring cur = GetCurrentPath();
    if (cur.empty()) return false;
    std::wstring stem = base_name;
    std::wstring ext;
    size_t dot = base_name.rfind(L'.');
    if (dot != std::wstring::npos) {
        stem = base_name.substr(0, dot);
        ext  = base_name.substr(dot);
    }
    std::wstring target = cur + L"\\" + base_name;
    for (int i = 2; GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES && i < 1000; ++i) {
        target = cur + L"\\" + stem + L" (" + std::to_wstring(i) + L")" + ext;
    }
    HANDLE h = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, target.c_str(), nullptr);
    return true;
}

bool ShellBrowserController::OpenTerminalHere() const {
    std::wstring cur = GetCurrentPath();
    if (cur.empty()) cur = L"C:\\";
    // Prefer Windows Terminal if installed, otherwise cmd.exe
    HINSTANCE res = ShellExecuteW(explorer_hwnd_, L"open", L"wt.exe",
                                  (L"-d \"" + cur + L"\"").c_str(), cur.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(res) <= 32) {
        res = ShellExecuteW(explorer_hwnd_, L"open", L"cmd.exe",
                            nullptr, cur.c_str(), SW_SHOWNORMAL);
    }
    return reinterpret_cast<INT_PTR>(res) > 32;
}

bool ShellBrowserController::OpenInNewWindow(const std::wstring& path) const {
    if (path.empty()) return false;
    HINSTANCE res = ShellExecuteW(explorer_hwnd_, L"open", L"explorer.exe",
                                  (L"\"" + path + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

bool ShellBrowserController::ShowProperties(const std::wstring& path) const {
    if (path.empty()) return false;
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask  = SEE_MASK_INVOKEIDLIST;
    sei.hwnd   = explorer_hwnd_;
    sei.lpVerb = L"properties";
    sei.lpFile = path.c_str();
    sei.nShow  = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
}

bool ShellBrowserController::ToggleTopMost() {
    if (!explorer_hwnd_) return false;
    topmost_ = !topmost_;
    return SetWindowPos(explorer_hwnd_,
                        topmost_ ? HWND_TOPMOST : HWND_NOTOPMOST,
                        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE;
}

bool ShellBrowserController::SetOpacity(BYTE alpha) {
    if (!explorer_hwnd_) return false;
    opacity_ = alpha;
    LONG_PTR ex = GetWindowLongPtrW(explorer_hwnd_, GWL_EXSTYLE);
    if (alpha < 255) {
        SetWindowLongPtrW(explorer_hwnd_, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        return SetLayeredWindowAttributes(explorer_hwnd_, 0, alpha, LWA_ALPHA) != FALSE;
    } else {
        SetWindowLongPtrW(explorer_hwnd_, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        RedrawWindow(explorer_hwnd_, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
        return true;
    }
}

bool ShellBrowserController::CopyTextToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) {
        CloseClipboard();
        return false;
    }
    void* p = GlobalLock(hMem);
    if (p) {
        memcpy(p, text.c_str(), bytes);
        GlobalUnlock(hMem);
        SetClipboardData(CF_UNICODETEXT, hMem);
    } else {
        GlobalFree(hMem);
    }
    CloseClipboard();
    return true;
}

std::vector<DirItemInfo> EnumerateDirectory(const std::wstring& dir_path,
                                            bool include_files,
                                            size_t max_items) {
    std::vector<DirItemInfo> dirs, files;
    if (dir_path.empty()) return dirs;

    std::wstring pattern = dir_path;
    if (pattern.back() != L'\\') pattern.push_back(L'\\');
    pattern.push_back(L'*');

    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return dirs;

    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!is_dir && !include_files) continue;

        DirItemInfo info;
        info.name      = fd.cFileName;
        info.full_path = dir_path + (dir_path.back() == L'\\' ? L"" : L"\\") + fd.cFileName;
        info.is_dir    = is_dir;
        info.file_size = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
        if (is_dir) dirs.push_back(std::move(info));
        else        files.push_back(std::move(info));

        if (dirs.size() + files.size() >= max_items) break;
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);

    auto cmp = [](const DirItemInfo& a, const DirItemInfo& b) {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    };
    std::sort(dirs.begin(), dirs.end(), cmp);
    std::sort(files.begin(), files.end(), cmp);

    dirs.insert(dirs.end(),
                std::make_move_iterator(files.begin()),
                std::make_move_iterator(files.end()));
    return dirs;
}

} // namespace qt
