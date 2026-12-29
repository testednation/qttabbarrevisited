# CLAUDE.md

Guidance for working in `qttabbarrevisited` (v2.0.0 Native C/C++20 Reimplementation).

## Architecture Overview

QTTabBar Revisited is a **zero-dependency native C/C++20 Windows Explorer Shell Extension & Manager** (no .NET Framework, no CLR hosting inside `explorer.exe`, no WPF/WinForms, and zero external runtime DLLs).

### Modules

- `include/qt/` & `src/core/` — Portable C++20 core (compiles on Linux & Windows):
  - `qt_enums.h/.cpp` — Exact binary-compatible persisted `BindAction` and `MouseChord` contracts (never renumber existing ordinals).
  - `qt_config.h/.cpp` — 12-category configuration schema with HKCU Registry (`HKCU\Software\QTTabBar\Config\*`) and portable JSON import/export.
  - `qt_tab_model.h/.cpp` — Tab state machine (insert/close policies, travel history, lock, clone, tear-off, sort, ambiguous disambiguation, closed-tab & recent-file MRU, session serialization, live filter).
  - `qt_groups.h/.cpp` & `qt_apps.h/.cpp` — Tab groups and user application launcher with `%cd%`, `%c%`, `%d%`, `%f%`, `%s%` variable expansion.
  - `qt_i18n.h/.cpp` — Zero-dependency parser for `Translations/Lng_QTTabBar_*.xml`.
  - `qt_encoding.h/.cpp` — Text encoding detector (UTF-8, UTF-16 LE/BE, UTF-32, ASCII, CJK heuristics, binary check).
  - `qt_hash.h/.cpp` — Pure C++ RFC-compliant streaming MD5, SHA-1, SHA-256, SHA-512 file hasher.
  - `qt_plugin_api.h` — Pure C ABI native plugin contract (`QTPlugin_Register`).
- `src/shell/` — Native Win32 COM Shell Extension (`QTTabBar.dll`):
  - `band_objects.h/.cpp` — COM `BandObjectBase` (`IDeskBand2`, `IObjectWithSite`, `IInputObject`, `IPersistStream`), `QTTabBarBand`, `QTButtonBarBand`, `QTDesktopToolBand`, `QTAutoLoaderBHO`, `QTContextMenuExt`.
  - `shell_browser.h/.cpp` — RAII `PidlWrapper`, `IShellBrowser`/`IFolderView2` wrapper, Explorer view subclassing.
  - `hook_engine.h/.cpp` — Thread-safe MinHook inline hooking engine.
  - `instance_manager.h/.cpp` — `HWND_MESSAGE` + `WM_COPYDATA` cross-process IPC hub.
  - `plugin_host.h/.cpp` — Native C ABI `.dll` plugin loader.
  - `dll_exports.cpp` & `QTTabBar.def` — `DllMain`, `DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, `DllUnregisterServer`.
- `src/ui/` — Native Win32/GDI+ double-buffered UI (`theme`, `tab_strip`, `button_bar`, `popups`, `hash_dialog`, `options_dialog`).
- `src/app/` — `QTTabBarManager.exe` (CLI registration, portable JSON config import/export, standalone Options/Hash dialogs, live Explorer Workbench, `--shot` PNG capture).
- `plugins/` — Built-in native C ABI plugins (`QTClock.dll`, `QTFileTools.dll`).
- `tests/test_core.cpp` — Automated unit test suite.
- `installer/QTTabBar.iss` — Unified Inno Setup 6 installer script (x64 & x86).

## Build & Test

```bash
# Linux native unit tests
make test

# Cross-compile Win64 (x86_64) & Win32 (i686) zero-dependency binaries + PE audit
make all

# Package portable ZIPs + SHA256SUMS.txt
make dist
```

On Windows with MSVC / CMake:

```powershell
cmake -S . -B build-x64 -A x64
cmake --build build-x64 --config Release
ctest --test-dir build-x64 -C Release --output-on-failure
```
