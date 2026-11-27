cmake_minimum_required(VERSION 3.29)
project(GDBrowser VERSION 0.1.0 LANGUAGES CXX)

if (NOT WIN32)
    message(FATAL_ERROR "GD Browser v0.1.0 currently supports Windows only (Win32 + WebView2).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK is not set. Install/configure the Geode SDK first.")
endif()

# Download the official Microsoft WebView2 C++ SDK from NuGet at configure time.
# This is a development dependency only; the Evergreen WebView2 Runtime is
# supplied by the user's Windows installation and is not bundled by this mod.
set(WEBVIEW2_VERSION "1.0.4370.26")
set(WEBVIEW2_ROOT "${CMAKE_BINARY_DIR}/_deps/webview2-${WEBVIEW2_VERSION}")
set(WEBVIEW2_INCLUDE_DIR "${WEBVIEW2_ROOT}/build/native/include")

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(WEBVIEW2_ARCH "x64")
else()
    message(FATAL_ERROR "GD Browser v0.1.0 requires a 64-bit Windows build.")
endif()

set(WEBVIEW2_LOADER_LIB "${WEBVIEW2_ROOT}/build/native/${WEBVIEW2_ARCH}/WebView2LoaderStatic.lib")
if (NOT EXISTS "${WEBVIEW2_INCLUDE_DIR}/WebView2.h" OR NOT EXISTS "${WEBVIEW2_LOADER_LIB}")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/_deps")
    set(WEBVIEW2_NUPKG "${CMAKE_BINARY_DIR}/_deps/webview2-${WEBVIEW2_VERSION}.nupkg")
    set(WEBVIEW2_URL "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/${WEBVIEW2_VERSION}/microsoft.web.webview2.${WEBVIEW2_VERSION}.nupkg")
    message(STATUS "Downloading Microsoft WebView2 SDK ${WEBVIEW2_VERSION} from NuGet...")
    file(DOWNLOAD "${WEBVIEW2_URL}" "${WEBVIEW2_NUPKG}" SHOW_PROGRESS TLS_VERIFY ON STATUS WEBVIEW2_DOWNLOAD_STATUS)
    list(GET WEBVIEW2_DOWNLOAD_STATUS 0 WEBVIEW2_DOWNLOAD_CODE)
    if (NOT WEBVIEW2_DOWNLOAD_CODE EQUAL 0)
        list(GET WEBVIEW2_DOWNLOAD_STATUS 1 WEBVIEW2_DOWNLOAD_MESSAGE)
        message(FATAL_ERROR "Could not download WebView2 SDK: ${WEBVIEW2_DOWNLOAD_MESSAGE}. Check your internet connection and retry geode build.")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${WEBVIEW2_NUPKG}" DESTINATION "${WEBVIEW2_ROOT}")
endif()

if (NOT EXISTS "${WEBVIEW2_INCLUDE_DIR}/WebView2.h")
    message(FATAL_ERROR "WebView2.h was not found in the downloaded NuGet package.")
endif()
if (NOT EXISTS "${WEBVIEW2_LOADER_LIB}")
    message(FATAL_ERROR "WebView2LoaderStatic.lib was not found for ${WEBVIEW2_ARCH}.")
endif()

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/BrowserWindow.cpp
)

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
setup_geode_mod(${PROJECT_NAME})

target_include_directories(${PROJECT_NAME} PRIVATE "${WEBVIEW2_INCLUDE_DIR}")
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(${PROJECT_NAME}
    "${WEBVIEW2_LOADER_LIB}"
    ole32
    oleaut32
    user32
    shell32
    shlwapi
    comctl32
    version
)
