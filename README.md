# QTTabBar Revisited (Native C/C++20)

[![Version](https://img.shields.io/badge/version-2.0.0-0067C0.svg)](https://github.com/testednation/qttabbarrevisited/releases)
[![Language](https://img.shields.io/badge/C%2FC%2B%2B-C%2B%2B20-blue.svg)](#architecture)
[![Runtime](https://img.shields.io/badge/dependencies-Zero%20.NET%20%7C%20Zero%20CRT%20DLLs-brightgreen.svg)](#zero-dependency-native-binaries)
[![License](https://img.shields.io/badge/license-GPLv3-green.svg)](LICENSE.txt)

**QTTabBar Revisited v2.0.0** is a complete, ground-up **100% Native C/C++20 Win32 + COM + GDI+ reimplementation** of QTTabBar for Windows File Explorer — eliminating the legacy .NET Framework 4.8, CLR hosting inside `explorer.exe`, WinForms, WPF, WCF, and WiX dependencies.

![QTTabBar Revisited Native C++20 Workbench (Dark Mode)](screenshots/qttabbar-native-dark.png)
*Native C++20 Win32/GDI+ TabStrip, ButtonBar, Live Filter Box, Hover Preview Tooltip, SubDirTip Flyout, and Built-in SHA-256 Hasher rendered in Dark Mode.*

<details>
<summary>View Light Mode Screenshot</summary>

![QTTabBar Revisited Native C++20 Workbench (Light Mode)](screenshots/qttabbar-native-light.png)

</details>

---

## Why Native C/C++20?

| Metric | Legacy QTTabBar (.NET 4.8) | QTTabBar Revisited v2.0 (Native C++20) |
|---|---|---|
| **Runtime in `explorer.exe`** | Full CLR + WinForms + WPF + WCF | **Zero runtime dependencies** (stock Win32 DLLs only) |
| **COM Registration** | `RegAsm.exe` + GAC + WiX custom actions | Standard native `regsvr32 QTTabBar.dll` |
| **Options Dialog Open Time** | ~600–1200 ms (WPF cold boot) | **< 10 ms** native Win32 dialog |
| **Memory Overhead / Window** | ~45–90 MB managed heap | **< 4 MB** native working set |
| **Plugin ABI** | .NET reflection (`QTPluginLib.dll`) | Pure C ABI (`include/qt/qt_plugin_api.h`) |
| **MinGW / MSVC Portability** | VS 2022 + WiX 3.14 Windows-only | Cross-compiles on Linux (MinGW-w64 x64/x86) & MSVC |

---

## Features Implemented

### Explorer Shell Integration (`QTTabBar.dll`)
- **All 5 Classic COM CLSIDs** (100% registry-compatible with existing Explorer band & settings layouts):
  - `QTTabBar` (`{D2BF470E-ED1C-487F-A333-2BD8835EB6CE}`) — `IDeskBand2` / `IObjectWithSite` / `IInputObject` / `IPersistStream`
  - `QTButtonBar` (`{D2BF470E-ED1C-487F-A666-2BD8835EB6CE}`) — Command & filter toolbar band
  - `QTDesktopTool` (`{D2BF470E-ED1C-487F-A555-2BD8835EB6CE}`) — Taskbar/Desktop quick launcher band
  - `AutoLoader` (`{D2BF470E-ED1C-487F-A777-2BD8835EB6CE}`) — Windows 10/11 BHO auto-attach
  - `ContextMenuOptions` (`{B3FFB6A3-3BC5-4D2F-8C49-6432D7174A3E}`) — Folder background right-click **"QTTabBar Options"**
- **Integrated Thread-Safe MinHook Engine**: Hooks `CoCreateInstance`, `RegisterDragDrop`, `SHCreateShellFolderView` (`MessageSFVCB`, `CreateViewWindow3`, `OnActivateSelection`), `IShellBrowser::BrowseObject`, `ITravelLogEx::TravelToEntry`, `UpdateWindowList`, and `SHOpenFolderAndSelectItems`.
- **Explorer View Subclassing**: Double-click empty space to go up one level, Ctrl+Double-click to open Windows Terminal / cmd here, middle-click folder to open in new tab, Backspace up-level, Shift+Wheel horizontal scroll.
- **Zero-WCF Cross-Process IPC**: `HWND_MESSAGE` + `WM_COPYDATA` hub syncs settings, groups, apps, and open-tab commands across Explorer processes instantly.

### Core Tab Engine & Utilities
- **Full Tab State Machine**: Multi-row owner-drawn tabs, active accent bar, lock badges, close buttons (hover/Alt modes), `+` new tab button, drag-to-reorder, ambiguous tab disambiguation (`src (core)` vs `src (ui)`), per-tab back/forward/first/last history, closed-tab MRU restore, session save/restore (including locked-only mode), sort by name/path/activity, and live filter box.
- **12-Category Settings & 14-Section Native Options Dialog**: Preserves persisted `BindAction` & `MouseChord` enum contracts (`HKCU\Software\QTTabBar\Config\*`) plus portable JSON `--export` / `--import`.
- **Tab Groups & User Applications Launcher**: Nested user apps with `%cd%`, `%c%`, `%d%`, `%f%`, `%s%` macro expansion.
- **Hover Previews & SubDirTips**: GDI+ image thumbnails, pure C++ multi-encoding text previewer (ASCII, UTF-8/BOM, UTF-16 LE/BE, UTF-32, Shift-JIS/GBK heuristics, binary filter), and folder hover flyouts.
- **Built-in Native File Hash Computer**: Zero-dependency RFC-compliant streaming **MD5, SHA-1, SHA-256, SHA-512** with worker thread, drag-and-drop, and duplicate-hash row color highlighting.
- **Native XML Localization**: Parses all 8 bundled `Translations/Lng_QTTabBar_*.xml` language packs (`en`, `zh`, `de`, `es`, `fr_FR`, `br`, `ru`, `tr`).
- **Pure C ABI Plugin SDK**: Built-in `QTClock.dll` and `QTFileTools.dll` plugins using `include/qt/qt_plugin_api.h`.

---

## Installation

### Option 1: Unified Installer (Recommended)
Download `QTTabBarRevisited-2.0.0-Setup.exe` from [GitHub Releases](https://github.com/testednation/qttabbarrevisited/releases). It automatically installs the matching x64 or x86 native binaries, plugins, and translations, and registers `QTTabBar.dll`.

### Option 2: Portable ZIP
Extract `QTTabBarRevisited-2.0.0-win64-portable.zip` (or `win32`) and register from an elevated prompt:
```powershell
regsvr32 QTTabBar.dll
# Or via the manager CLI:
.\QTTabBarManager.exe --register
```

To unregister:
```powershell
regsvr32 /u QTTabBar.dll
```

### Manager CLI Switches (`QTTabBarManager.exe`)
- `QTTabBarManager.exe` — Launch the standalone Native Explorer Workbench
- `QTTabBarManager.exe --options` — Open the 14-section Native Options Dialog
- `QTTabBarManager.exe --hash <file1> [file2 ...]` — Open the File Hash Computer
- `QTTabBarManager.exe --register` / `--unregister` — Register/unregister `QTTabBar.dll`
- `QTTabBarManager.exe --export settings.json` / `--import settings.json` — Backup or restore config
- `QTTabBarManager.exe --shot out.png [--dark|--light]` — Render and export UI screenshot

---

## Building from Source

### Linux Cross-Compile (MinGW-w64 Win64 + Win32 + Native Tests + PE Audit)
```bash
make test       # Build & run 125+ native C++20 unit tests on Linux
make win64      # Cross-compile static zero-dep x86_64 binaries
make win32      # Cross-compile static zero-dep i686 binaries
make pe-audit   # Verify ZERO libgcc/libstdc++/libwinpthread DLL imports
make dist       # Package portable ZIPs + SHA256SUMS.txt
```

### Windows Native Build (CMake + MSVC)
```powershell
cmake -S . -B build-x64 -A x64
cmake --build build-x64 --config Release
ctest --test-dir build-x64 -C Release --output-on-failure
```

---

## License

Licensed under the [GNU General Public License v3.0](LICENSE.txt).
Based on QTTabBar by Quizo, Paul Accisano, indiff, and contributors.
