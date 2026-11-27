# GD Browser

GD Browser is a Windows-only browser companion for the Geometry Dash editor. Press **BROWSER** in the editor playback menu to open a resizable Microsoft Edge WebView2 window owned by Geometry Dash. It is intended for keeping YouTube decoration tutorials, documentation, and reference pages nearby while building levels.

The first release uses a separate native Windows window rather than drawing the browser as a texture inside Geometry Dash. Browser profile data is stored in `%LOCALAPPDATA%\GD-Browser\WebView2`.

**Requirements:** Windows x64, Geometry Dash 2.2091, Geode 6.0.0, and the Microsoft Edge WebView2 Evergreen Runtime. The WebView2 C++ SDK is downloaded by CMake for building and is not bundled into the mod.
