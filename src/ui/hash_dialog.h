// QTTabBar Native File Hash Computer Dialog (replaces WinForms FileHashComputerForm.cs)

#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "qt/qt_enums.h"
#include "theme.h"

namespace qt::ui {

class HashDialogWnd {
public:
    HashDialogWnd();
    ~HashDialogWnd();

    bool Show(HINSTANCE hinst, HWND owner, const std::vector<std::wstring>& initial_files, bool dark = false);
    void AddFiles(const std::vector<std::wstring>& files);
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
    static DWORD WINAPI WorkerThreadProc(LPVOID param);

    void StartHashing();
    void StopWorker();
    void RefreshDuplicateColors();
    void LayoutControls(int w, int h);

    struct RowItem {
        std::wstring file_path;
        std::wstring hash_hex;
        int          dup_group = -1;
        bool         done      = false;
    };

    HWND                 hwnd_        = nullptr;
    HWND                 list_hwnd_   = nullptr;
    HWND                 combo_algo_  = nullptr;
    HWND                 btn_copy_    = nullptr;
    HWND                 btn_clear_   = nullptr;
    HWND                 btn_close_   = nullptr;
    HWND                 chk_topmost_ = nullptr;
    HFONT                font_        = nullptr;
    UiPalette            palette_     = MakePalette(false);
    HashAlgorithm        algo_        = HashAlgorithm::SHA256;
    std::vector<RowItem> rows_;
    HANDLE               worker_      = nullptr;
    volatile LONG        cancel_flag_ = 0;
};

} // namespace qt::ui
