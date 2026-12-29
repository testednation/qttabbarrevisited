# QTTabBar Revisited (Native C++20) — Cross-Platform Build System
# Supports: Linux native tests, MinGW-w64 Win64 (x86_64), MinGW-w64 Win32 (i686), PE Audit, Dist Packaging.

VERSION := 2.0.0

HOST_CXX   ?= g++
X64_CC     ?= x86_64-w64-mingw32-gcc
X64_CXX    ?= x86_64-w64-mingw32-g++
X64_RC     ?= x86_64-w64-mingw32-windres
X64_OBJDUMP?= x86_64-w64-mingw32-objdump

X86_CC     ?= i686-w64-mingw32-gcc
X86_CXX    ?= i686-w64-mingw32-g++
X86_RC     ?= i686-w64-mingw32-windres
X86_OBJDUMP?= i686-w64-mingw32-objdump

CORE_SRCS := \
	src/core/qt_log.cpp \
	src/core/qt_enums.cpp \
	src/core/qt_config.cpp \
	src/core/qt_tab_model.cpp \
	src/core/qt_groups.cpp \
	src/core/qt_apps.cpp \
	src/core/qt_i18n.cpp \
	src/core/qt_encoding.cpp \
	src/core/qt_hash.cpp

SHELL_SRCS := \
	src/shell/shell_browser.cpp \
	src/shell/hook_engine.cpp \
	src/shell/instance_manager.cpp \
	src/shell/plugin_host.cpp \
	src/shell/band_objects.cpp \
	src/shell/dll_exports.cpp

UI_SRCS := \
	src/ui/theme.cpp \
	src/ui/tab_strip.cpp \
	src/ui/button_bar.cpp \
	src/ui/popups.cpp \
	src/ui/hash_dialog.cpp \
	src/ui/options_dialog.cpp

MINHOOK_CPP_SRCS := \
	MinHook/src/buffer.cpp \
	MinHook/src/export.cpp \
	MinHook/src/hook.cpp \
	MinHook/src/thread.cpp \
	MinHook/src/trampoline.cpp

MINHOOK_X64_C := MinHook/src/HDE64/src/hde64.c
MINHOOK_X86_C := MinHook/src/HDE32/hde32.c

COMMON_INC := -Iinclude -Isrc -IMinHook
WIN_CXXFLAGS := -std=c++20 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0601 -D_WIN32_IE=0x0700 $(COMMON_INC)
WIN_CFLAGS   := -O2 -ffunction-sections -fdata-sections $(COMMON_INC)
WIN_STATIC   := -s -static -static-libgcc -static-libstdc++ -Wl,--gc-sections,--enable-stdcall-fixup
WIN_LIBS     := -lole32 -loleaut32 -luuid -lshell32 -lshlwapi -lcomctl32 -lgdiplus -lgdi32 -luser32 -ladvapi32 -lmsimg32 -luxtheme -ldwmapi

.PHONY: all test win64 win32 pe-audit dist clean

all: test win64 win32 pe-audit

test: build/linux/qttabbar_tests
	./build/linux/qttabbar_tests

build/linux/qttabbar_tests: $(CORE_SRCS) tests/test_core.cpp
	@mkdir -p build/linux
	$(HOST_CXX) -std=c++20 -O2 -Wall -Wextra $(COMMON_INC) $(CORE_SRCS) tests/test_core.cpp -o $@

# ============================================================================
# Win64 (x86_64) Zero-Dependency Native Build
# ============================================================================
win64: build/x64/QTTabBar.dll build/x64/QTTabBarManager.exe build/x64/Plugins/QTClock.dll build/x64/Plugins/QTFileTools.dll build/x64/qttabbar_tests.exe

build/x64/hde64.o: $(MINHOOK_X64_C)
	@mkdir -p build/x64
	$(X64_CC) $(WIN_CFLAGS) -c $< -o $@

build/x64/resource.o: src/app/resource.rc assets/QTTabBar.ico
	@mkdir -p build/x64
	$(X64_RC) $< -O coff -o $@

build/x64/QTTabBar.dll: $(CORE_SRCS) $(SHELL_SRCS) $(UI_SRCS) $(MINHOOK_CPP_SRCS) build/x64/hde64.o build/x64/resource.o src/shell/QTTabBar.def
	@mkdir -p build/x64
	$(X64_CXX) -shared $(WIN_CXXFLAGS) $(CORE_SRCS) $(SHELL_SRCS) $(UI_SRCS) $(MINHOOK_CPP_SRCS) build/x64/hde64.o build/x64/resource.o src/shell/QTTabBar.def $(WIN_STATIC) $(WIN_LIBS) -o $@

build/x64/QTTabBarManager.exe: $(CORE_SRCS) src/shell/shell_browser.cpp src/shell/instance_manager.cpp src/shell/plugin_host.cpp $(UI_SRCS) src/app/main.cpp build/x64/resource.o
	@mkdir -p build/x64
	$(X64_CXX) -mwindows -municode $(WIN_CXXFLAGS) $(CORE_SRCS) src/shell/shell_browser.cpp src/shell/instance_manager.cpp src/shell/plugin_host.cpp $(UI_SRCS) src/app/main.cpp build/x64/resource.o $(WIN_STATIC) $(WIN_LIBS) -o $@

build/x64/Plugins/QTClock.dll: plugins/qtclock/qtclock.cpp
	@mkdir -p build/x64/Plugins
	$(X64_CXX) -shared $(WIN_CXXFLAGS) $< $(WIN_STATIC) -luser32 -o $@

build/x64/Plugins/QTFileTools.dll: plugins/qtfiletools/qtfiletools.cpp
	@mkdir -p build/x64/Plugins
	$(X64_CXX) -shared $(WIN_CXXFLAGS) $< $(WIN_STATIC) -luser32 -o $@

build/x64/qttabbar_tests.exe: $(CORE_SRCS) tests/test_core.cpp
	@mkdir -p build/x64
	$(X64_CXX) $(WIN_CXXFLAGS) $(CORE_SRCS) tests/test_core.cpp $(WIN_STATIC) -lshell32 -ladvapi32 -o $@

# ============================================================================
# Win32 (i686) Zero-Dependency Native Build
# ============================================================================
win32: build/x86/QTTabBar.dll build/x86/QTTabBarManager.exe build/x86/Plugins/QTClock.dll build/x86/Plugins/QTFileTools.dll build/x86/qttabbar_tests.exe

build/x86/hde32.o: $(MINHOOK_X86_C)
	@mkdir -p build/x86
	$(X86_CC) $(WIN_CFLAGS) -c $< -o $@

build/x86/resource.o: src/app/resource.rc assets/QTTabBar.ico
	@mkdir -p build/x86
	$(X86_RC) $< -O coff -o $@

build/x86/QTTabBar.dll: $(CORE_SRCS) $(SHELL_SRCS) $(UI_SRCS) $(MINHOOK_CPP_SRCS) build/x86/hde32.o build/x86/resource.o src/shell/QTTabBar.def
	@mkdir -p build/x86
	$(X86_CXX) -shared $(WIN_CXXFLAGS) $(CORE_SRCS) $(SHELL_SRCS) $(UI_SRCS) $(MINHOOK_CPP_SRCS) build/x86/hde32.o build/x86/resource.o src/shell/QTTabBar.def $(WIN_STATIC) $(WIN_LIBS) -o $@

build/x86/QTTabBarManager.exe: $(CORE_SRCS) src/shell/shell_browser.cpp src/shell/instance_manager.cpp src/shell/plugin_host.cpp $(UI_SRCS) src/app/main.cpp build/x86/resource.o
	@mkdir -p build/x86
	$(X86_CXX) -mwindows -municode $(WIN_CXXFLAGS) $(CORE_SRCS) src/shell/shell_browser.cpp src/shell/instance_manager.cpp src/shell/plugin_host.cpp $(UI_SRCS) src/app/main.cpp build/x86/resource.o $(WIN_STATIC) $(WIN_LIBS) -o $@

build/x86/Plugins/QTClock.dll: plugins/qtclock/qtclock.cpp
	@mkdir -p build/x86/Plugins
	$(X86_CXX) -shared $(WIN_CXXFLAGS) $< $(WIN_STATIC) -luser32 -o $@

build/x86/Plugins/QTFileTools.dll: plugins/qtfiletools/qtfiletools.cpp
	@mkdir -p build/x86/Plugins
	$(X86_CXX) -shared $(WIN_CXXFLAGS) $< $(WIN_STATIC) -luser32 -o $@

build/x86/qttabbar_tests.exe: $(CORE_SRCS) tests/test_core.cpp
	@mkdir -p build/x86
	$(X86_CXX) $(WIN_CXXFLAGS) $(CORE_SRCS) tests/test_core.cpp $(WIN_STATIC) -lshell32 -ladvapi32 -o $@

# ============================================================================
# Zero-Dependency PE Import Table Audit
# ============================================================================
pe-audit: win64 win32
	@echo "=== Auditing PE imports (must contain ZERO MinGW/C++ runtime DLLs) ==="
	@for f in build/x64/QTTabBar.dll build/x64/QTTabBarManager.exe build/x64/Plugins/QTClock.dll build/x64/Plugins/QTFileTools.dll; do \
		echo "Checking $$f:"; \
		$(X64_OBJDUMP) -p "$$f" | grep "DLL Name:" | tee /tmp/qt_imp.txt; \
		if grep -qiE "libgcc|libstdc\+\+|libwinpthread" /tmp/qt_imp.txt; then echo "FAIL: forbidden MinGW DLL import in $$f"; exit 1; fi; \
	done
	@for f in build/x86/QTTabBar.dll build/x86/QTTabBarManager.exe build/x86/Plugins/QTClock.dll build/x86/Plugins/QTFileTools.dll; do \
		echo "Checking $$f:"; \
		$(X86_OBJDUMP) -p "$$f" | grep "DLL Name:" | tee /tmp/qt_imp.txt; \
		if grep -qiE "libgcc|libstdc\+\+|libwinpthread" /tmp/qt_imp.txt; then echo "FAIL: forbidden MinGW DLL import in $$f"; exit 1; fi; \
	done
	@echo "=== PE Import Audit PASSED ==="

# ============================================================================
# Release Portable Packaging + SHA256SUMS
# ============================================================================
dist: win64 win32 pe-audit
	@rm -rf dist && mkdir -p dist/stage-x64/Plugins dist/stage-x86/Plugins
	@cp build/x64/QTTabBar.dll build/x64/QTTabBarManager.exe LICENSE.txt README.md dist/stage-x64/
	@cp build/x64/Plugins/*.dll dist/stage-x64/Plugins/
	@cp -r Translations dist/stage-x64/
	@cp build/x86/QTTabBar.dll build/x86/QTTabBarManager.exe LICENSE.txt README.md dist/stage-x86/
	@cp build/x86/Plugins/*.dll dist/stage-x86/Plugins/
	@cp -r Translations dist/stage-x86/
	@(cd dist/stage-x64 && zip -qr ../QTTabBarRevisited-$(VERSION)-win64-portable.zip .)
	@(cd dist/stage-x86 && zip -qr ../QTTabBarRevisited-$(VERSION)-win32-portable.zip .)
	@cp dist/QTTabBarRevisited-$(VERSION)-win64-portable.zip dist/QTTabBarRevisited.zip
	@rm -rf dist/stage-x64 dist/stage-x86
	@(cd dist && sha256sum QTTabBarRevisited-$(VERSION)-win64-portable.zip QTTabBarRevisited-$(VERSION)-win32-portable.zip > SHA256SUMS.txt)
	@cat dist/SHA256SUMS.txt

clean:
	rm -rf build dist
