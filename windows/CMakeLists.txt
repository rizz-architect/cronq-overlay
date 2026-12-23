cmake_minimum_required(VERSION 3.18)  # file(ARCHIVE_EXTRACT) for the WebView2 package
project(cronq_windows C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "windows/ targets Windows (MSVC or a MinGW / llvm-mingw cross compiler).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CRONQ_ALLOW_CUSTOM_VERSION "Allow version strings outside 0.1..0.99 / 1.0" OFF)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CRONQ_VERSION)
string(STRIP "${CRONQ_VERSION}" CRONQ_VERSION)
if(NOT CRONQ_ALLOW_CUSTOM_VERSION AND NOT CRONQ_VERSION MATCHES "^(0\\.([1-9]|[1-9][0-9])(\\.[1-9][0-9]*)?|1\\.0)$")
    message(FATAL_ERROR "Invalid CRONQ_VERSION '${CRONQ_VERSION}'. Use 0.1..0.99 or 1.0 (or pass -DCRONQ_ALLOW_CUSTOM_VERSION=ON).")
endif()
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
    @ONLY
)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CORE_SOURCES
    src/common.cpp
    src/crash_handler.cpp
    src/geometry.cpp
    src/log_rotate.cpp
    src/config.cpp
    src/input.cpp
    src/input_logic.cpp
    src/lock_logic.cpp
    src/theme.cpp
    src/theme_logic.cpp
    src/killswitch.cpp
    src/image_logic.cpp
    src/image_codec.cpp
    src/overlay.cpp
    src/dx_frame.cpp
    src/raise.cpp
    src/hotkey.cpp
    src/ipc.cpp
    src/app.cpp
    src/browser_logic.cpp
    src/jsonlite.cpp
    src/browser.cpp
    src/live_audio.cpp
    src/live_stt.cpp
    src/live_llm.cpp
    src/live_session.cpp
    src/ui_bridge.cpp
    src/focus_guard.cpp
    src/god_copy.cpp
    src/god_copy_worker.cpp
    src/ghost.cpp
    src/ghost_logic.cpp
    src/ini_writer.cpp
    src/key_translate.cpp
    src/snap.cpp
    src/screen_capture.cpp
    src/wgc_capture.cpp
    src/capture_logic.cpp
    src/snap_logic.cpp
    src/live_turn_logic.cpp
    src/license_gate.cpp
    src/purge.cpp
    src/purge_logic.cpp
    src/update.cpp
    src/update_logic.cpp
)

add_library(cronq_core STATIC ${CORE_SOURCES})
target_include_directories(cronq_core PUBLIC src "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(cronq_core PUBLIC user32 gdi32 dwmapi shell32 advapi32 ole32 oleaut32 wtsapi32 windowscodecs winhttp bcrypt crypt32 wintrust d3d11 dxgi dxguid runtimeobject)
target_compile_definitions(cronq_core PUBLIC UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)

# Standalone no-admin console & overlay binaries (no Launcher, no license gate, no Windows Service).
add_executable(cronq src/main.cpp)
target_compile_definitions(cronq PRIVATE CRONQ_CONSOLE CRONQ_DIRECT_STANDALONE=1)
target_link_libraries(cronq PRIVATE cronq_core)

add_executable(cronqw WIN32 src/main.cpp)
target_compile_definitions(cronqw PRIVATE CRONQ_DIRECT_STANDALONE=1)
target_link_libraries(cronqw PRIVATE cronq_core)

if(MSVC)
    set(CRONQ_MSVC_HARDEN_COMPILE
        "$<$<CONFIG:Release>:/O2>"
        "$<$<CONFIG:Release>:/GL>"
        "$<$<CONFIG:Release>:/Gy>"
        "$<$<CONFIG:Release>:/GS>"
        "$<$<CONFIG:Release>:/guard:cf>"
        "$<$<CONFIG:Release>:/GR->"
    )
    set(CRONQ_MSVC_HARDEN_LINK
        "$<$<CONFIG:Release>:/LTCG>"
        "$<$<CONFIG:Release>:/OPT:REF>"
        "$<$<CONFIG:Release>:/OPT:ICF>"
        "$<$<CONFIG:Release>:/DYNAMICBASE>"
        "$<$<CONFIG:Release>:/NXCOMPAT>"
        "$<$<CONFIG:Release>:/GUARD:CF>"
    )
    target_compile_options(cronq_core PRIVATE /W3 /utf-8 /permissive- ${CRONQ_MSVC_HARDEN_COMPILE})
    foreach(t cronq cronqw)
        target_compile_options(${t} PRIVATE /W3 /utf-8 /permissive- ${CRONQ_MSVC_HARDEN_COMPILE})
        target_link_options(${t} PRIVATE ${CRONQ_MSVC_HARDEN_LINK} "/MANIFESTUAC:level='asInvoker' uiAccess='false'")
    endforeach()
    set_target_properties(cronqw PROPERTIES LINK_FLAGS "/ENTRY:mainCRTStartup")
else()
    foreach(t cronq_core cronq cronqw)
        target_compile_options(${t} PRIVATE -Wall -Wextra)
        if(NOT t STREQUAL "cronq_core")
            target_link_options(${t} PRIVATE -static -municode)
        endif()
    endforeach()
endif()

add_executable(sendkeys tests/sendkeys.cpp)
target_link_libraries(sendkeys PRIVATE user32)

option(CRONQ_WEBVIEW2 "Build with WebView2 support (downloads the SDK from NuGet)" ON)
if(CRONQ_WEBVIEW2)
    include(cmake/FetchWebView2.cmake)
    target_include_directories(cronq_core PUBLIC "${WEBVIEW2_INCLUDE_DIR}")
    if(NOT MSVC)
        target_include_directories(cronq_core PUBLIC compat)
    endif()
    target_compile_definitions(cronq_core PUBLIC CRONQ_WEBVIEW2=1)
    target_link_libraries(cronq_core PUBLIC ole32 oleaut32)
    foreach(t cronq cronqw)
        add_custom_command(TARGET ${t} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${WEBVIEW2_LOADER_DLL}" "$<TARGET_FILE_DIR:${t}>")
    endforeach()
    add_executable(webview2_compile_check tests/webview2_compile_check.cpp)
    target_link_libraries(webview2_compile_check PRIVATE cronq_core)
    add_executable(browser_runtime_test tests/browser_runtime_test.cpp)
    add_executable(theme_runtime_test tests/theme_runtime_test.cpp)
    target_link_libraries(theme_runtime_test PRIVATE cronq_core)
    add_dependencies(theme_runtime_test cronq_ui)
    if(MSVC)
        target_compile_options(theme_runtime_test PRIVATE /utf-8)
        target_compile_options(browser_runtime_test PRIVATE /utf-8)
    endif()
    target_link_libraries(browser_runtime_test PRIVATE cronq_core shlwapi)
    add_dependencies(browser_runtime_test cronq_ui)
endif()

set(CRONQ_RUNTIME_DIR "${CMAKE_CURRENT_BINARY_DIR}")
if(CMAKE_CONFIGURATION_TYPES)
    string(APPEND CRONQ_RUNTIME_DIR "/$<CONFIG>")
endif()
add_custom_target(cronq_ui ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/ui" "${CRONQ_RUNTIME_DIR}/ui")
add_dependencies(cronq cronq_ui)
add_dependencies(cronqw cronq_ui)

add_executable(runtime_test tests/runtime_test.cpp)
target_link_libraries(runtime_test PRIVATE cronq_core psapi)

enable_testing()
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME config_key_parity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/config_key_parity.py")
    add_test(NAME transparent_click_guard COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/transparent_click_guard.py")
endif()
add_executable(config_test tests/config_test.cpp)
target_link_libraries(config_test PRIVATE cronq_core)
if(MSVC)
    target_compile_options(config_test PRIVATE /W3 /utf-8 /permissive- "$<$<CONFIG:Release>:/GR->")
    target_link_options(config_test PRIVATE "$<$<CONFIG:Release>:/LTCG>")
endif()
set(CRONQ_FIXTURE "${CMAKE_CURRENT_SOURCE_DIR}/../shared/fixtures/config_defaults.ini")
add_test(NAME config_parser COMMAND config_test "${CRONQ_FIXTURE}")

foreach(t god_copy_protocol_test capture_logic_test browser_logic_test jsonlite_test log_rotate_test geometry_test ghost_logic_test snap_logic_test ini_writer_test key_translate_test input_logic_test lock_logic_test theme_logic_test image_logic_test image_codec_test crash_report_test recovery_logic_test purge_logic_test update_logic_test live_logic_test)
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} PRIVATE cronq_core)
    if(MSVC)
        target_compile_options(${t} PRIVATE /W3 /utf-8 /permissive- "$<$<CONFIG:Release>:/GR->")
        target_link_options(${t} PRIVATE "$<$<CONFIG:Release>:/LTCG>")
    else()
        target_compile_options(${t} PRIVATE -Wall -Wextra)
        target_link_options(${t} PRIVATE -static)
    endif()
    add_test(NAME ${t} COMMAND ${t})
endforeach()

add_executable(parity_config_test tests/parity_config_test.cpp)
target_link_libraries(parity_config_test PRIVATE cronq_core)
if(MSVC)
    target_compile_options(parity_config_test PRIVATE /W3 /utf-8 /permissive- "$<$<CONFIG:Release>:/GR->")
    target_link_options(parity_config_test PRIVATE "$<$<CONFIG:Release>:/LTCG>")
endif()
add_test(NAME parity_config COMMAND parity_config_test "${CRONQ_FIXTURE}")
