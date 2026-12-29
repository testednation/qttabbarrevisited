cmake_minimum_required(VERSION 3.16)
project(QTTabBarRevisited VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(QT_CORE_SOURCES
    src/core/qt_log.cpp
    src/core/qt_enums.cpp
    src/core/qt_config.cpp
    src/core/qt_tab_model.cpp
    src/core/qt_groups.cpp
    src/core/qt_apps.cpp
    src/core/qt_i18n.cpp
    src/core/qt_encoding.cpp
    src/core/qt_hash.cpp
)

add_library(qttabbar_core STATIC ${QT_CORE_SOURCES})
target_include_directories(qttabbar_core PUBLIC include src)

# Unit Tests (Linux & Windows)
add_executable(qttabbar_tests tests/test_core.cpp)
target_link_libraries(qttabbar_tests PRIVATE qttabbar_core)
if(WIN32)
    target_compile_definitions(qttabbar_core PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(qttabbar_tests PRIVATE shell32 advapi32)
endif()

enable_testing()
add_test(NAME CoreUnitTests COMMAND qttabbar_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

if(WIN32)
    set(QT_UI_SOURCES
        src/ui/theme.cpp
        src/ui/tab_strip.cpp
        src/ui/button_bar.cpp
        src/ui/popups.cpp
        src/ui/hash_dialog.cpp
        src/ui/options_dialog.cpp
    )

    set(QT_SHELL_SOURCES
        src/shell/shell_browser.cpp
        src/shell/hook_engine.cpp
        src/shell/instance_manager.cpp
        src/shell/plugin_host.cpp
        src/shell/band_objects.cpp
        src/shell/dll_exports.cpp
    )

    set(MINHOOK_SOURCES
        MinHook/src/buffer.cpp
        MinHook/src/export.cpp
        MinHook/src/hook.cpp
        MinHook/src/thread.cpp
        MinHook/src/trampoline.cpp
    )
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        list(APPEND MINHOOK_SOURCES MinHook/src/HDE64/src/hde64.c)
    else()
        list(APPEND MINHOOK_SOURCES MinHook/src/HDE32/hde32.c)
    endif()

    set(WIN_SYS_LIBS
        ole32 oleaut32 uuid shell32 shlwapi comctl32
        gdiplus gdi32 user32 advapi32 msimg32 uxtheme dwmapi
    )

    if(MINGW)
        add_link_options(-static -static-libgcc -static-libstdc++)
    endif()

    # Main Explorer COM Extension DLL (QTTabBar.dll)
    add_library(QTTabBar SHARED
        ${QT_SHELL_SOURCES}
        ${QT_UI_SOURCES}
        ${MINHOOK_SOURCES}
        src/app/resource.rc
        src/shell/QTTabBar.def
    )
    target_include_directories(QTTabBar PRIVATE include src MinHook)
    target_link_libraries(QTTabBar PRIVATE qttabbar_core ${WIN_SYS_LIBS})
    set_target_properties(QTTabBar PROPERTIES PREFIX "" OUTPUT_NAME "QTTabBar")

    # Standalone Manager & Explorer Workbench (QTTabBarManager.exe)
    add_executable(QTTabBarManager WIN32
        src/shell/shell_browser.cpp
        src/shell/instance_manager.cpp
        src/shell/plugin_host.cpp
        ${QT_UI_SOURCES}
        src/app/main.cpp
        src/app/resource.rc
    )
    target_include_directories(QTTabBarManager PRIVATE include src)
    target_link_libraries(QTTabBarManager PRIVATE qttabbar_core ${WIN_SYS_LIBS})
    if(MINGW)
        target_link_options(QTTabBarManager PRIVATE -municode)
    endif()

    # Built-in Native C ABI Plugins
    add_library(QTClock SHARED plugins/qtclock/qtclock.cpp)
    target_include_directories(QTClock PRIVATE include)
    target_link_libraries(QTClock PRIVATE user32)
    set_target_properties(QTClock PROPERTIES PREFIX "" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Plugins")

    add_library(QTFileTools SHARED plugins/qtfiletools/qtfiletools.cpp)
    target_include_directories(QTFileTools PRIVATE include)
    target_link_libraries(QTFileTools PRIVATE user32)
    set_target_properties(QTFileTools PROPERTIES PREFIX "" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Plugins")
endif()
