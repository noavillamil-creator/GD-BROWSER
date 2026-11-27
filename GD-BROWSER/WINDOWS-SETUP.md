# Windows setup and build

This project currently targets Windows x64 only because it uses Win32 APIs and Microsoft WebView2.

## Prerequisites

- Geometry Dash 2.2091
- Geode 6.0.0 CLI and SDK
- CMake 3.29 or newer
- Visual Studio C++ build tools
- Internet access for the first build (CMake downloads the WebView2 C++ SDK from NuGet)
- Microsoft Edge WebView2 Evergreen Runtime to run the mod

## Build

1. Open a Developer Command Prompt.
2. Change directory to the extracted project root.
3. Run `build.bat`.
4. Search the `build` directory for `noavillamil.gd_browser.geode`.
5. Install the package with Geode or copy it to your Geode mods folder.

The runtime is not bundled. Install it from the official Microsoft WebView2 page if the browser reports that the runtime is missing:
https://developer.microsoft.com/microsoft-edge/webview2/

## GitHub CI

Pushing this source repository triggers `.github/workflows/build-windows.yml`. Download the `GD-Browser-Windows` artifact from the successful Actions run to get the CI-built `.geode` file.
