// QTTabBar Native File Hash Computer Dialog Implementation

#include "hash_dialog.h"
#include "qt/qt_hash.h"
#include "qt/qt_tab_model.h"
#include "qt/qt_version.h"
#include "../shell/shell_browser.h"
#include <commctrl.h>
#include <shellapi.h>
#include <map>

namespace qt::ui {

namespace {
enum : UINT {
    kIdHashList    = 42001,
    kIdAlgoCombo   = 42002,
    kIdBtnCopy     = 42003,
    kIdBtnClear    = 42004,
    kIdBtnClose    = 42005,
    kIdChkTopMost  = 42006,
    kMsgHashRowDone= WM_APP + 101,
};

struct HashRowMsg {
    size_t       index;
    std::wstring hex;
};
} // namespace

HashDialogWnd::HashDialogWnd() = default;

HashDialogWnd::~HashDialogWnd() {
    StopWorker();
    if (hwnd_) DestroyWindow(hwnd_);
    if (font_) DeleteObject(font_);
}

void HashDialogWnd::StopWorker() {
    InterlockedExchange(&cancel_flag_, 1);
    if (worker_) {
        WaitForSingleObject(worker_, 2000);
        CloseHandle(worker_);
        worker_ = nullptr;
    }
    InterlockedExchange(&cancel_flag_, 0);
}

bool HashDialogWnd::Show(HINSTANCE hinst, HWND owner,
                         const std::vector<std::wstring>& initial_files, bool dark) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    palette_ = MakePalette(dark);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &WndProc;
    wc.hInstance     = hinst;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = ipc::kHashWindowClass;
    RegisterClassExW(&wc);

    int w = 720, h = 400;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    hwnd_ = CreateWindowExW(WS_EX_ACCEPTFILES, ipc::kHashWindowClass,
                            L"QTTabBar - File Hash Computer",
                            WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
                            x, y, w, h, owner, nullptr, hinst, this);
    if (!hwnd_) return false;

    UINT dpi = GetWindowDpiSafe(hwnd_);
    font_ = CreateUiFont(9, dpi, false);

    combo_algo_ = CreateWindowExW(0, L"COMBOBOX", L"",
                                  WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  12, 10, 120, 160, hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kIdAlgoCombo)),
                                  hinst, nullptr);
    SendMessageW(combo_algo_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"MD5"));
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"SHA-1"));
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"SHA-256"));
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"SHA-512"));
    SendMessageW(combo_algo_, CB_SETCURSEL, 2, 0); // SHA-256 default

    chk_topmost_ = CreateWindowExW(0, L"BUTTON", L"Always on top",
                                   WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   148, 12, 130, 22, hwnd_,
                                   reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kIdChkTopMost)),
                                   hinst, nullptr);
    SendMessageW(chk_topmost_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    list_hwnd_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                 WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS,
                                 12, 44, w - 24, h - 98, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kIdHashList)),
                                 hinst, nullptr);
    ListView_SetExtendedListViewStyle(list_hwnd_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    SendMessageW(list_hwnd_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH;
    col.pszText = const_cast<wchar_t*>(L"File");
    col.cx = 240;
    ListView_InsertColumn(list_hwnd_, 0, &col);
    col.pszText = const_cast<wchar_t*>(L"Hash");
    col.cx = 420;
    ListView_InsertColumn(list_hwnd_, 1, &col);

    auto mkBtn = [&](const wchar_t* text, UINT id) {
        HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 0, 0, 96, 28, hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), hinst, nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return b;
    };
    btn_copy_  = mkBtn(L"Copy Hash", kIdBtnCopy);
    btn_clear_ = mkBtn(L"Clear",     kIdBtnClear);
    btn_close_ = mkBtn(L"Close",     kIdBtnClose);

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    LayoutControls(rc.right - rc.left, rc.bottom - rc.top);

    if (!initial_files.empty()) {
        AddFiles(initial_files);
    }
    return true;
}

void HashDialogWnd::LayoutControls(int w, int h) {
    if (list_hwnd_) SetWindowPos(list_hwnd_, nullptr, 12, 44, std::max(100, w - 24), std::max(80, h - 96), SWP_NOZORDER);
    int by = h - 40;
    if (btn_copy_)  SetWindowPos(btn_copy_,  nullptr, 12, by, 100, 28, SWP_NOZORDER);
    if (btn_clear_) SetWindowPos(btn_clear_, nullptr, 120, by, 86, 28, SWP_NOZORDER);
    if (btn_close_) SetWindowPos(btn_close_, nullptr, w - 98, by, 86, 28, SWP_NOZORDER);
}

void HashDialogWnd::AddFiles(const std::vector<std::wstring>& files) {
    StopWorker();
    for (const auto& f : files) {
        RowItem item;
        item.file_path = f;
        item.hash_hex  = L"Computing...";
        int idx = static_cast<int>(rows_.size());
        rows_.push_back(std::move(item));

        std::wstring name = TabBarModel::ExtractFolderName(f);
        LVITEMW lvi{};
        lvi.mask    = LVIF_TEXT;
        lvi.iItem   = idx;
        lvi.pszText = const_cast<wchar_t*>(name.c_str());
        ListView_InsertItem(list_hwnd_, &lvi);
        ListView_SetItemText(list_hwnd_, idx, 1, const_cast<wchar_t*>(L"Computing..."));
    }
    StartHashing();
}

void HashDialogWnd::StartHashing() {
    StopWorker();
    if (rows_.empty()) return;
    worker_ = CreateThread(nullptr, 0, &WorkerThreadProc, this, 0, nullptr);
}

DWORD WINAPI HashDialogWnd::WorkerThreadProc(LPVOID param) {
    auto* self = reinterpret_cast<HashDialogWnd*>(param);
    for (size_t i = 0; i < self->rows_.size(); ++i) {
        if (InterlockedCompareExchange(&self->cancel_flag_, 0, 0) != 0) break;
        if (self->rows_[i].done) continue;

        auto res = ComputeFileHash(self->algo_, self->rows_[i].file_path,
                                   [self](uint64_t, uint64_t) {
                                       return InterlockedCompareExchange(&self->cancel_flag_, 0, 0) == 0;
                                   });
        auto* msg = new HashRowMsg{i, res.ok ? res.hex_upper : L"<Error reading file>"};
        if (!PostMessageW(self->hwnd_, kMsgHashRowDone, 0, reinterpret_cast<LPARAM>(msg))) {
            delete msg;
            break;
        }
    }
    return 0;
}

void HashDialogWnd::RefreshDuplicateColors() {
    std::map<std::wstring, int> freq;
    for (const auto& r : rows_) {
        if (r.done && !r.hash_hex.empty() && r.hash_hex[0] != L'<') {
            freq[r.hash_hex]++;
        }
    }
    std::map<std::wstring, int> group_id;
    int next_grp = 0;
    for (auto& r : rows_) {
        if (r.done && freq[r.hash_hex] > 1) {
            auto it = group_id.find(r.hash_hex);
            if (it == group_id.end()) {
                group_id[r.hash_hex] = next_grp++;
            }
            r.dup_group = group_id[r.hash_hex];
        } else {
            r.dup_group = -1;
        }
    }
    InvalidateRect(list_hwnd_, nullptr, FALSE);
}

LRESULT CALLBACK HashDialogWnd::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    HashDialogWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = reinterpret_cast<HashDialogWnd*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<HashDialogWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->HandleMessage(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT HashDialogWnd::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SIZE:
            LayoutControls(LOWORD(lp), HIWORD(lp));
            return 0;

        case WM_DROPFILES: {
            HDROP hDrop = reinterpret_cast<HDROP>(wp);
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::wstring> dropped;
            for (UINT i = 0; i < count; ++i) {
                wchar_t path[MAX_PATH * 2] = {};
                if (DragQueryFileW(hDrop, i, path, MAX_PATH * 2)) {
                    dropped.emplace_back(path);
                }
            }
            DragFinish(hDrop);
            AddFiles(dropped);
            return 0;
        }

        case kMsgHashRowDone: {
            auto* m = reinterpret_cast<HashRowMsg*>(lp);
            if (m) {
                if (m->index < rows_.size()) {
                    rows_[m->index].hash_hex = m->hex;
                    rows_[m->index].done     = true;
                    ListView_SetItemText(list_hwnd_, static_cast<int>(m->index), 1,
                                         const_cast<wchar_t*>(rows_[m->index].hash_hex.c_str()));
                    RefreshDuplicateColors();
                }
                delete m;
            }
            return 0;
        }

        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<NMHDR*>(lp);
            if (nm && nm->idFrom == kIdHashList && nm->code == NM_CUSTOMDRAW) {
                auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lp);
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    size_t idx = static_cast<size_t>(cd->nmcd.dwItemSpec);
                    if (idx < rows_.size() && rows_[idx].dup_group >= 0) {
                        static const COLORREF kDupPalette[] = {
                            RGB(215, 245, 220), RGB(215, 232, 252), RGB(255, 240, 210), RGB(248, 220, 245)
                        };
                        cd->clrTextBk = kDupPalette[rows_[idx].dup_group % 4];
                    }
                    return CDRF_DODEFAULT;
                }
            }
            break;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wp);
            UINT code = HIWORD(wp);
            if (id == kIdAlgoCombo && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(combo_algo_, CB_GETCURSEL, 0, 0));
                algo_ = static_cast<HashAlgorithm>(sel);
                StopWorker();
                for (size_t i = 0; i < rows_.size(); ++i) {
                    rows_[i].done = false;
                    rows_[i].dup_group = -1;
                    ListView_SetItemText(list_hwnd_, static_cast<int>(i), 1, const_cast<wchar_t*>(L"Computing..."));
                }
                StartHashing();
                return 0;
            }
            if (id == kIdChkTopMost) {
                bool on = (SendMessageW(chk_topmost_, BM_GETCHECK, 0, 0) == BST_CHECKED);
                SetWindowPos(hwnd_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE);
                return 0;
            }
            if (id == kIdBtnCopy) {
                std::wstring out;
                for (const auto& r : rows_) {
                    if (!out.empty()) out += L"\r\n";
                    out += r.hash_hex + L"  " + TabBarModel::ExtractFolderName(r.file_path);
                }
                if (!out.empty()) ShellBrowserController::CopyTextToClipboard(hwnd_, out);
                return 0;
            }
            if (id == kIdBtnClear) {
                StopWorker();
                rows_.clear();
                ListView_DeleteAllItems(list_hwnd_);
                return 0;
            }
            if (id == kIdBtnClose) {
                DestroyWindow(hwnd_);
                return 0;
            }
            break;
        }

        case WM_DESTROY:
            StopWorker();
            hwnd_ = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace qt::ui
