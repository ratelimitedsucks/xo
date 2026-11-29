cmake_minimum_required(VERSION 3.20)
cmake_policy(SET CMP0091 NEW)
project(XO LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT everywhere so the result is one self-contained .exe
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---- FreeType (static, no external dependencies) ---------------------------
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/freetype EXCLUDE_FROM_ALL)

# ---- Dear ImGui -------------------------------------------------------------
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/misc/freetype/imgui_freetype.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends ${IMGUI_DIR}/misc/freetype)
target_compile_definitions(imgui PUBLIC
    IMGUI_ENABLE_FREETYPE
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    IMGUI_DISABLE_DEMO_WINDOWS
    IMGUI_DISABLE_DEBUG_TOOLS)
target_link_libraries(imgui PUBLIC freetype)

set(XO_DEFS UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
set(XO_OPTS /W4 /wd4100 /wd4505 /utf-8 /permissive- /EHsc /MP)
set(XO_SYSLIBS winhttp bcrypt winmm ws2_32 pdh iphlpapi wevtapi d3d11 d3dcompiler advapi32 ole32 oleaut32 taskschd shell32 shlwapi user32 runtimeobject version wofutil powrprof srclient ntdll)

# ---- Core: data model, catalog, engine (no UI; shared by the app and the tests) ----
add_library(xocore STATIC
    src/bench.cpp
    src/catalog.cpp
    src/catalog_xlite.cpp
    src/catalog_extras.cpp
    src/cli.cpp
    src/engine.cpp
    src/journal.cpp
    src/look.cpp
    src/look_appearance.cpp
    src/sandbox.cpp
    src/sysinfo.cpp
    src/util.cpp)
target_include_directories(xocore PUBLIC src)
target_compile_definitions(xocore PUBLIC ${XO_DEFS})
target_compile_options(xocore PRIVATE ${XO_OPTS})
target_link_libraries(xocore PUBLIC ${XO_SYSLIBS})

# ---- XO.exe -----------------------------------------------------------------
set_property(SOURCE res/app.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/res/preview-xlite-start.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/res/preview-xlite-explorer.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/res/preview-xlite-context.png")
add_executable(XO WIN32
    src/main.cpp
    src/gfx.cpp
    src/window.cpp
    src/ui.cpp
    src/theme.cpp
    src/settings.cpp
    src/startup.cpp
    src/state.cpp
    src/view_shell.cpp
    src/view_overview.cpp
    src/view_tweaks.cpp
    src/view_toolkit.cpp
    src/view_preview.cpp
    src/view_activity.cpp
    src/view_settings.cpp
    src/view_dialogs.cpp
    src/view_bench.cpp
    src/view_look.cpp
    res/app.rc)
target_compile_options(XO PRIVATE ${XO_OPTS})
target_link_libraries(XO PRIVATE xocore imgui d3d11 dxgi dwmapi windowscodecs gdi32 wbemuuid)
target_link_options(XO PRIVATE /MANIFEST:NO /OPT:REF /OPT:ICF)

# ---- xo-cli.exe: console twin of the headless mode (synchronous, real stdout) -------
add_executable(xo-cli src/cli_main.cpp res/cli.rc)
target_compile_options(xo-cli PRIVATE ${XO_OPTS})
target_link_libraries(xo-cli PRIVATE xocore)
target_link_options(xo-cli PRIVATE /MANIFEST:NO)

# ---- Tests (console, never elevated, touches only HKCU\Software\XO-Test) ------
add_executable(xo_tests tests/test_main.cpp)
target_compile_options(xo_tests PRIVATE ${XO_OPTS})
target_link_libraries(xo_tests PRIVATE xocore)
