# GD Browser v0.1.0

A Windows-only Geode mod that opens a Microsoft Edge WebView2 browser window owned by Geometry Dash. It is designed to keep YouTube decoration tutorials and other reference pages visible while editing levels.

## Features

- **BROWSER** button in the Geometry Dash editor playback menu.
- Resizable native browser window owned by the Geometry Dash window.
- YouTube start page, Back, Forward, Reload, and Go controls.
- Address bar accepts URLs or sends plain text to Google Search.
- Persistent WebView2 profile data under `%LOCALAPPDATA%\GD-Browser\WebView2`.
- Configurable start page and initial window size in Geode settings.

## Compatibility

- Windows 10/11 x64
- Geometry Dash 2.2091
- Geode 6.0.0
- Microsoft Edge WebView2 Evergreen Runtime

This release uses a floating native Windows window. The browser is not yet composited into the Geometry Dash Cocos scene as an in-game texture.

## Build locally

1. Install the Geode CLI and the matching Geode 6.0.0 SDK.
2. Install CMake 3.29 or newer and the Visual Studio C++ build tools.
3. Extract this repository and open a Developer Command Prompt.
4. Run `build.bat` from the project root.
5. The build creates `noavillamil.gd_browser.geode` somewhere under `build/`.

On the first configure, CMake downloads Microsoft's WebView2 C++ SDK (`1.0.4370.26`) from NuGet. This is only a build dependency. The end user's PC must have the WebView2 Evergreen Runtime installed; it is not bundled in the `.geode` file.

## GitHub Actions build

This repository includes `.github/workflows/build-windows.yml`. Push the source to GitHub and open the **Actions** tab. The workflow builds the Windows x64 mod and uploads a `GD-Browser-Windows` artifact containing the `.geode` package. This CI output is the preferred release candidate over a locally built package.

## Create a GitHub Release

1. Wait for the Windows build workflow to finish successfully.
2. Open that workflow run and download the `GD-Browser-Windows` artifact.
3. Extract the artifact and confirm it contains `noavillamil.gd_browser.geode`.
4. Create a new GitHub Release with tag `v0.1.0` and title `GD Browser v0.1.0`.
5. Attach the `.geode` file to the release and publish it.
6. Submit the direct `.geode` asset URL to the Geode Index using `geode index mods create` or the Geode website.

Do not replace an existing release asset for a published version. Geode's index uses package checksums, so release assets should remain immutable.

## Source and issues

Source: https://github.com/noavillamil-creator/GD-BROWSER

Issues: https://github.com/noavillamil-creator/GD-BROWSER/issues

## License

MIT. See [LICENSE](LICENSE).
