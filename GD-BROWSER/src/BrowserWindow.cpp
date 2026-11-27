#include "BrowserWindow.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>
#include <CommCtrl.h>
#include <wrl.h>
#include <wrl/event.h>
#include <WebView2.h>

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {
    constexpr wchar_t WINDOW_CLASS[] = L"GDBrowserWebView2Window";
    constexpr int TOOLBAR_HEIGHT = 44;
    constexpr int BUTTON_BACK = 1001;
    constexpr int BUTTON_FORWARD = 1002;
    constexpr int BUTTON_RELOAD = 1003;
    constexpr int BUTTON_YOUTUBE = 1004;
    constexpr int EDIT_ADDRESS = 1005;
    constexpr int BUTTON_GO = 1006;

    HWND g_window = nullptr;
    HWND g_address = nullptr;
    HWND g_back = nullptr;
    HWND g_forward = nullptr;
    HWND g_reload = nullptr;
    HWND g_youtube = nullptr;
    HWND g_go = nullptr;
    WNDPROC g_previousAddressProc = nullptr;

    ComPtr<ICoreWebView2Environment> g_environment;
    ComPtr<ICoreWebView2Controller> g_controller;
    ComPtr<ICoreWebView2> g_webView;

    bool g_classRegistered = false;
    HINSTANCE g_moduleInstance = nullptr;
    bool g_comInitialized = false;

    std::wstring utf8ToWide(const std::string& value) {
        if (value.empty()) return {};
        const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
        if (required <= 0) return {};
        std::wstring result(static_cast<size_t>(required), L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), required);
        return result;
    }

    void showError(HWND owner, const wchar_t* message) {
        MessageBoxW(owner, message, L"GD Browser", MB_OK | MB_ICONERROR);
    }

    std::wstring readAddress() {
        if (!g_address) return {};
        const int length = GetWindowTextLengthW(g_address);
        if (length <= 0) return {};
        std::wstring value(static_cast<size_t>(length) + 1, L'\0');
        const int copied = GetWindowTextW(g_address, value.data(), length + 1);
        if (copied < 0) return {};
        value.resize(static_cast<size_t>(copied));
        return value;
    }

    std::wstring normalizeAddress(std::wstring value) {
        const auto first = value.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos) return L"https://www.youtube.com/";
        const auto last = value.find_last_not_of(L" \t\r\n");
        value = value.substr(first, last - first + 1);

        auto startsWith = [&value](std::wstring_view prefix) {
            return value.size() >= prefix.size() &&
                _wcsnicmp(value.c_str(), prefix.data(), prefix.size()) == 0;
        };

        if (startsWith(L"https://") || startsWith(L"http://") || startsWith(L"file://")) {
            return value;
        }

        // Treat strings that look like hostnames as URLs and everything else as a search.
        if (value.find(L' ') == std::wstring::npos && value.find(L'.') != std::wstring::npos) {
            return L"https://" + value;
        }

        std::wstring query;
        query.reserve(value.size());
        for (wchar_t ch : value) {
            if (ch == L' ') query.push_back(L'+');
            else query.push_back(ch);
        }
        return L"https://www.google.com/search?q=" + query;
    }

    void navigateTo(const std::wstring& address) {
        if (!g_webView) return;
        const auto url = normalizeAddress(address);
        const HRESULT hr = g_webView->Navigate(url.c_str());
        if (FAILED(hr)) {
            geode::log::error("GD Browser: WebView2 Navigate failed (HRESULT 0x{:08X})", static_cast<unsigned long>(hr));
        }
    }

    void updateNavigationButtons() {
        if (!g_webView) return;
        BOOL canBack = FALSE;
        BOOL canForward = FALSE;
        g_webView->get_CanGoBack(&canBack);
        g_webView->get_CanGoForward(&canForward);
        if (g_back) EnableWindow(g_back, canBack == TRUE);
        if (g_forward) EnableWindow(g_forward, canForward == TRUE);
    }

    void updateWebViewBounds(HWND hwnd) {
        if (!g_controller || !IsWindow(hwnd)) return;
        RECT client{};
        GetClientRect(hwnd, &client);
        RECT bounds{ 0, TOOLBAR_HEIGHT, client.right, client.bottom };
        g_controller->put_Bounds(bounds);
    }

    void layoutToolbar(HWND hwnd) {
        RECT client{};
        GetClientRect(hwnd, &client);
        const int width = client.right - client.left;
        const int buttonY = 7;
        const int buttonH = 29;
        const int gap = 5;
        int x = 8;

        if (g_back) SetWindowPos(g_back, nullptr, x, buttonY, 48, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
        x += 48 + gap;
        if (g_forward) SetWindowPos(g_forward, nullptr, x, buttonY, 48, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
        x += 48 + gap;
        if (g_reload) SetWindowPos(g_reload, nullptr, x, buttonY, 58, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
        x += 58 + gap;
        if (g_youtube) SetWindowPos(g_youtube, nullptr, x, buttonY, 76, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
        x += 76 + gap;

        const int goWidth = 48;
        const int addressWidth = std::max(80, width - x - goWidth - 8 - gap);
        if (g_address) SetWindowPos(g_address, nullptr, x, buttonY + 1, addressWidth, buttonH - 2, SWP_NOZORDER | SWP_NOACTIVATE);
        x += addressWidth + gap;
        if (g_go) SetWindowPos(g_go, nullptr, x, buttonY, goWidth, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);

        updateWebViewBounds(hwnd);
    }

    LRESULT CALLBACK addressEditProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_KEYDOWN && wParam == VK_RETURN) {
            navigateTo(readAddress());
            return 0;
        }
        return g_previousAddressProc
            ? CallWindowProcW(g_previousAddressProc, hwnd, message, wParam, lParam)
            : DefWindowProcW(hwnd, message, wParam, lParam);
    }

    void createToolbar(HWND hwnd) {
        const HINSTANCE instance = g_moduleInstance ? g_moduleInstance : GetModuleHandleW(nullptr);
        auto makeButton = [hwnd, instance](const wchar_t* label, int id) {
            HWND control = CreateWindowExW(
                0, L"BUTTON", label,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                0, 0, 40, 28, hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr
            );
            if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            return control;
        };

        g_back = makeButton(L"Back", BUTTON_BACK);
        g_forward = makeButton(L"Next", BUTTON_FORWARD);
        g_reload = makeButton(L"Reload", BUTTON_RELOAD);
        g_youtube = makeButton(L"YouTube", BUTTON_YOUTUBE);
        g_go = makeButton(L"Go", BUTTON_GO);

        g_address = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"https://www.youtube.com/",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_AUTOHSCROLL,
            0, 0, 200, 26, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(EDIT_ADDRESS)), instance, nullptr
        );
        if (g_address) {
            SendMessageW(g_address, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            g_previousAddressProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
                g_address, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(addressEditProc)
            ));
        }
        layoutToolbar(hwnd);
    }

    void createWebView(HWND hwnd) {
        if (!IsWindow(hwnd)) return;

        if (!g_comInitialized) {
            const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(comHr)) {
                showError(hwnd, L"GD Browser could not initialize COM on the Geometry Dash UI thread. Restart Geometry Dash and try again.");
                return;
            }
            g_comInitialized = true;
        }

        const wchar_t* localAppData = _wgetenv(L"LOCALAPPDATA");
        std::filesystem::path userDataPath = localAppData
            ? std::filesystem::path(localAppData) / L"GD-Browser" / L"WebView2"
            : std::filesystem::temp_directory_path() / L"GD-Browser-WebView2";
        std::error_code fsError;
        std::filesystem::create_directories(userDataPath, fsError);
        if (fsError) {
            showError(hwnd, L"GD Browser could not create its WebView2 user-data folder in LocalAppData.");
            return;
        }
        const std::wstring userData = userDataPath.wstring();

        const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
            nullptr,
            userData.c_str(),
            nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [hwnd](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                    if (!IsWindow(hwnd) || hwnd != g_window) return S_OK;
                    if (FAILED(result) || !environment) {
                        showError(hwnd, L"GD Browser could not start Microsoft Edge WebView2. Install the Microsoft Edge WebView2 Evergreen Runtime, then restart Geometry Dash.");
                        geode::log::error("GD Browser: WebView2 environment creation failed (HRESULT 0x{:08X})", static_cast<unsigned long>(result));
                        return result;
                    }

                    g_environment = environment;
                    const HRESULT controllerHr = g_environment->CreateCoreWebView2Controller(
                        hwnd,
                        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [hwnd](HRESULT controllerResult, ICoreWebView2Controller* controller) -> HRESULT {
                                if (!IsWindow(hwnd) || hwnd != g_window) return S_OK;
                                if (FAILED(controllerResult) || !controller) {
                                    showError(hwnd, L"GD Browser could not create the browser view. Check the WebView2 Runtime installation.");
                                    geode::log::error("GD Browser: WebView2 controller creation failed (HRESULT 0x{:08X})", static_cast<unsigned long>(controllerResult));
                                    return controllerResult;
                                }

                                g_controller = controller;
                                const HRESULT coreHr = g_controller->get_CoreWebView2(g_webView.GetAddressOf());
                                if (FAILED(coreHr) || !g_webView) {
                                    showError(hwnd, L"GD Browser could not initialize the WebView2 page renderer.");
                                    return FAILED(coreHr) ? coreHr : E_FAIL;
                                }

                                ComPtr<ICoreWebView2Settings> settings;
                                if (SUCCEEDED(g_webView->get_Settings(settings.GetAddressOf())) && settings) {
                                    settings->put_IsScriptEnabled(TRUE);
                                    settings->put_AreDefaultScriptDialogsEnabled(TRUE);
                                    settings->put_AreDefaultContextMenusEnabled(TRUE);
                                    settings->put_IsStatusBarEnabled(TRUE);
                                    settings->put_IsWebMessageEnabled(TRUE);
                                    settings->put_AreDevToolsEnabled(TRUE);
                                }

                                EventRegistrationToken sourceChangedToken{};
                                g_webView->add_SourceChanged(
                                    Callback<ICoreWebView2SourceChangedEventHandler>(
                                        [](ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
                                            if (!sender || !g_address) return S_OK;
                                            LPWSTR source = nullptr;
                                            if (SUCCEEDED(sender->get_Source(&source)) && source) {
                                                SetWindowTextW(g_address, source);
                                                CoTaskMemFree(source);
                                            }
                                            updateNavigationButtons();
                                            return S_OK;
                                        }
                                    ).Get(),
                                    &sourceChangedToken
                                );

                                updateWebViewBounds(hwnd);
                                g_controller->put_IsVisible(TRUE);
                                const auto startPage = geode::Mod::get()->getSettingValue<std::string>("start-page");
                                auto startPageWide = utf8ToWide(startPage);
                                if (startPageWide.empty()) startPageWide = L"https://www.youtube.com/";
                                navigateTo(startPageWide);
                                updateNavigationButtons();
                                return S_OK;
                            }
                        ).Get()
                    );

                    if (FAILED(controllerHr)) {
                        showError(hwnd, L"GD Browser failed while creating its WebView2 controller.");
                    }
                    return controllerHr;
                }
            ).Get()
        );

        if (FAILED(hr)) {
            showError(hwnd, L"GD Browser could not start WebView2. Check the WebView2 Runtime installation.");
            geode::log::error("GD Browser: CreateCoreWebView2EnvironmentWithOptions failed (HRESULT 0x{:08X})", static_cast<unsigned long>(hr));
        }
    }

    LRESULT CALLBACK browserWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
            case WM_CREATE:
                g_window = hwnd;
                createToolbar(hwnd);
                return 0;

            case WM_SIZE:
                if (wParam == SIZE_MINIMIZED) {
                    if (g_controller) g_controller->put_IsVisible(FALSE);
                } else {
                    if (g_controller) g_controller->put_IsVisible(TRUE);
                    layoutToolbar(hwnd);
                }
                return 0;

            case WM_MOVE:
                if (g_controller) g_controller->NotifyParentWindowPositionChanged();
                return 0;

            case WM_COMMAND: {
                const int id = LOWORD(wParam);
                const int notification = HIWORD(wParam);
                if (id == BUTTON_BACK && notification == BN_CLICKED && g_webView) {
                    BOOL canGo = FALSE;
                    g_webView->get_CanGoBack(&canGo);
                    if (canGo) g_webView->GoBack();
                    return 0;
                }
                if (id == BUTTON_FORWARD && notification == BN_CLICKED && g_webView) {
                    BOOL canGo = FALSE;
                    g_webView->get_CanGoForward(&canGo);
                    if (canGo) g_webView->GoForward();
                    return 0;
                }
                if (id == BUTTON_RELOAD && notification == BN_CLICKED && g_webView) {
                    g_webView->Reload();
                    return 0;
                }
                if (id == BUTTON_YOUTUBE && notification == BN_CLICKED) {
                    navigateTo(L"https://www.youtube.com/");
                    return 0;
                }
                if (id == BUTTON_GO && notification == BN_CLICKED) {
                    navigateTo(readAddress());
                    return 0;
                }
                if (id == EDIT_ADDRESS && notification == EN_MAXTEXT) {
                    return 0;
                }
                break;
            }

            case WM_GETMINMAXINFO: {
                auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
                info->ptMinTrackSize.x = 640;
                info->ptMinTrackSize.y = 420;
                return 0;
            }

            case WM_CLOSE:
                DestroyWindow(hwnd);
                return 0;

            case WM_DESTROY:
                if (g_controller) {
                    g_controller->Close();
                    g_controller.Reset();
                }
                g_webView.Reset();
                g_environment.Reset();
                g_window = nullptr;
                g_address = nullptr;
                g_back = nullptr;
                g_forward = nullptr;
                g_reload = nullptr;
                g_youtube = nullptr;
                g_go = nullptr;
                // Keep the UI thread's single COM initialization alive. WebView2 may
                // still have an async completion queued while the window is closing.
                return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    bool registerWindowClass() {
        if (g_classRegistered) return true;
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = browserWindowProc;
        if (!g_moduleInstance) {
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(reinterpret_cast<const void*>(&browserWindowProc)),
                &g_moduleInstance
            );
            if (!g_moduleInstance) g_moduleInstance = GetModuleHandleW(nullptr);
        }
        wc.hInstance = g_moduleInstance;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = WINDOW_CLASS;

        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            geode::log::error("GD Browser: RegisterClassExW failed ({})", GetLastError());
            return false;
        }
        g_classRegistered = true;
        return true;
    }
}

namespace gd_browser {
    void openBrowser() {
        if (g_window && IsWindow(g_window)) {
            ShowWindow(g_window, SW_RESTORE);
            SetForegroundWindow(g_window);
            return;
        }

        // The editor button callback runs on the game's UI thread while GD is foreground.
        // Use the active top-level window as the owner; this avoids linking another GLFW copy.
        HWND owner = GetActiveWindow();
        if (!owner) owner = GetForegroundWindow();
        if (owner) owner = GetAncestor(owner, GA_ROOT);
        if (!owner || !IsWindow(owner)) {
            FLAlertLayer::create("GD Browser", "Could not locate the Geometry Dash window. Make sure the game is active, then try again.", "OK")->show();
            return;
        }

        if (!registerWindowClass()) {
            FLAlertLayer::create("GD Browser", "Could not register the browser window class. Check the Geode log.", "OK")->show();
            return;
        }

        int width = static_cast<int>(geode::Mod::get()->getSettingValue<int64_t>("browser-width"));
        int height = static_cast<int>(geode::Mod::get()->getSettingValue<int64_t>("browser-height"));
        width = std::clamp(width, 640, 2400);
        height = std::clamp(height, 420, 1600);

        RECT ownerRect{};
        GetWindowRect(owner, &ownerRect);
        const int ownerWidth = static_cast<int>(ownerRect.right - ownerRect.left);
        const int ownerHeight = static_cast<int>(ownerRect.bottom - ownerRect.top);
        const int x = static_cast<int>(ownerRect.left) + std::max(0, (ownerWidth - width) / 2);
        const int y = static_cast<int>(ownerRect.top) + std::max(0, (ownerHeight - height) / 2);

        HWND window = CreateWindowExW(
            WS_EX_TOOLWINDOW,
            WINDOW_CLASS,
            L"GD Browser - YouTube & Tutorials",
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
            x, y, width, height,
            owner,
            nullptr,
            g_moduleInstance ? g_moduleInstance : GetModuleHandleW(nullptr),
            nullptr
        );

        if (!window) {
            geode::log::error("GD Browser: CreateWindowExW failed ({})", GetLastError());
            FLAlertLayer::create("GD Browser", "Could not create the browser window. Check the Geode log.", "OK")->show();
            return;
        }

        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        createWebView(window);
        SetForegroundWindow(window);
    }

    void closeBrowser() {
        if (g_window && IsWindow(g_window)) {
            DestroyWindow(g_window);
        }
    }
}

#else

namespace gd_browser {
    void openBrowser() {}
    void closeBrowser() {}
}

#endif
