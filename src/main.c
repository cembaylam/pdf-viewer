/*
 * Ocecco PDF Viewer - WebView2 Version (Final with Debug)
 * Uses Microsoft Edge WebView2 for fast PDF rendering
 */

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif
#ifndef CINTERFACE
#define CINTERFACE
#endif

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdlib.h>
#include <stdio.h>
#include "WebView2.h"
#include "../resource.h"
#include "../logo_data.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")

#define APP_NAME L"Ocecco PDF Viewer"
#define APP_CLASS L"OceccoPDFViewerClass"
#define APP_MUTEX L"OceccoPDFViewer_SingleInstance"
#define ID_FILE_OPEN 1001
#define ID_FILE_EXIT 1002
#define COPYDATA_FILEPATH 1

// Debug logging (disabled in release)
#ifdef _DEBUG
static void DebugLog(const WCHAR *format, ...) {
    WCHAR buffer[1024];
    va_list args;
    va_start(args, format);
    vswprintf_s(buffer, 1024, format, args);
    va_end(args);
    OutputDebugStringW(buffer);
    OutputDebugStringW(L"\n");
}
#else
#define DebugLog(...) ((void)0)
#endif

// Global state
static HWND g_hwnd = NULL;
static HINSTANCE g_hInstance = NULL;
static ICoreWebView2Controller *g_controller = NULL;
static ICoreWebView2 *g_webview = NULL;
static ICoreWebView2Environment *g_environment = NULL;
static WCHAR g_filepath[MAX_PATH] = {0};
static WCHAR g_pendingFile[MAX_PATH] = {0};
static BOOL g_webviewReady = FALSE;
static BOOL g_initStarted = FALSE;

// Forward declarations
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
static void LoadPDF(const WCHAR *filepath);
static void InitWebView2(void);

// WebView2 callback implementations
typedef struct EnvironmentCompletedHandler {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl *lpVtbl;
    LONG refCount;
} EnvironmentCompletedHandler;

typedef struct ControllerCompletedHandler {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl *lpVtbl;
    LONG refCount;
} ControllerCompletedHandler;

typedef struct AcceleratorKeyPressedHandler {
    ICoreWebView2AcceleratorKeyPressedEventHandlerVtbl *lpVtbl;
    LONG refCount;
} AcceleratorKeyPressedHandler;

// Forward declare handlers
static HRESULT STDMETHODCALLTYPE EnvHandler_Invoke(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*, HRESULT, ICoreWebView2Environment*);
static HRESULT STDMETHODCALLTYPE CtrlHandler_Invoke(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*, HRESULT, ICoreWebView2Controller*);
static HRESULT STDMETHODCALLTYPE AccelKeyHandler_Invoke(ICoreWebView2AcceleratorKeyPressedEventHandler*, ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs*);

// IUnknown for EnvironmentCompletedHandler
static HRESULT STDMETHODCALLTYPE EnvHandler_QueryInterface(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This, REFIID riid, void **ppv) {
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE EnvHandler_AddRef(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    EnvironmentCompletedHandler *handler = (EnvironmentCompletedHandler*)This;
    return InterlockedIncrement(&handler->refCount);
}

static ULONG STDMETHODCALLTYPE EnvHandler_Release(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    EnvironmentCompletedHandler *handler = (EnvironmentCompletedHandler*)This;
    LONG ref = InterlockedDecrement(&handler->refCount);
    if (ref == 0) free(handler);
    return ref;
}

// IUnknown for ControllerCompletedHandler
static HRESULT STDMETHODCALLTYPE CtrlHandler_QueryInterface(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This, REFIID riid, void **ppv) {
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE CtrlHandler_AddRef(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    ControllerCompletedHandler *handler = (ControllerCompletedHandler*)This;
    return InterlockedIncrement(&handler->refCount);
}

static ULONG STDMETHODCALLTYPE CtrlHandler_Release(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    ControllerCompletedHandler *handler = (ControllerCompletedHandler*)This;
    LONG ref = InterlockedDecrement(&handler->refCount);
    if (ref == 0) free(handler);
    return ref;
}

// IUnknown for AcceleratorKeyPressedHandler
static HRESULT STDMETHODCALLTYPE AccelKeyHandler_QueryInterface(ICoreWebView2AcceleratorKeyPressedEventHandler *This, REFIID riid, void **ppv) {
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2AcceleratorKeyPressedEventHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE AccelKeyHandler_AddRef(ICoreWebView2AcceleratorKeyPressedEventHandler *This) {
    AcceleratorKeyPressedHandler *handler = (AcceleratorKeyPressedHandler*)This;
    return InterlockedIncrement(&handler->refCount);
}

static ULONG STDMETHODCALLTYPE AccelKeyHandler_Release(ICoreWebView2AcceleratorKeyPressedEventHandler *This) {
    AcceleratorKeyPressedHandler *handler = (AcceleratorKeyPressedHandler*)This;
    LONG ref = InterlockedDecrement(&handler->refCount);
    if (ref == 0) free(handler);
    return ref;
}

// AcceleratorKeyPressed handler - intercept Ctrl+O
static HRESULT STDMETHODCALLTYPE AccelKeyHandler_Invoke(
    ICoreWebView2AcceleratorKeyPressedEventHandler *This,
    ICoreWebView2Controller *sender,
    ICoreWebView2AcceleratorKeyPressedEventArgs *args)
{
    (void)This;
    (void)sender;
    
    COREWEBVIEW2_KEY_EVENT_KIND kind;
    ICoreWebView2AcceleratorKeyPressedEventArgs_get_KeyEventKind(args, &kind);
    
    if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) {
        UINT key;
        ICoreWebView2AcceleratorKeyPressedEventArgs_get_VirtualKey(args, &key);
        
        // Check for Ctrl+O
        if (key == 'O' && (GetKeyState(VK_CONTROL) & 0x8000)) {
            DebugLog(L"AccelKeyHandler: Ctrl+O detected");
            ICoreWebView2AcceleratorKeyPressedEventArgs_put_Handled(args, TRUE);
            PostMessage(g_hwnd, WM_COMMAND, ID_FILE_OPEN, 0);
            return S_OK;
        }
    }
    
    return S_OK;
}

static ICoreWebView2AcceleratorKeyPressedEventHandlerVtbl g_accelKeyHandlerVtbl = {
    AccelKeyHandler_QueryInterface,
    AccelKeyHandler_AddRef,
    AccelKeyHandler_Release,
    AccelKeyHandler_Invoke
};

// VTables
static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_envHandlerVtbl = {
    EnvHandler_QueryInterface,
    EnvHandler_AddRef,
    EnvHandler_Release,
    EnvHandler_Invoke
};

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_ctrlHandlerVtbl = {
    CtrlHandler_QueryInterface,
    CtrlHandler_AddRef,
    CtrlHandler_Release,
    CtrlHandler_Invoke
};

// Controller creation callback
static HRESULT STDMETHODCALLTYPE CtrlHandler_Invoke(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This,
    HRESULT result,
    ICoreWebView2Controller *controller)
{
    (void)This;
    
    DebugLog(L"CtrlHandler_Invoke: result=0x%08X, controller=%p", result, controller);
    
    if (FAILED(result) || !controller) {
        DebugLog(L"FAILED to create controller!");
        MessageBox(g_hwnd, L"Failed to create WebView2 controller.\nThis application requires Microsoft Edge WebView2 Runtime.", APP_NAME, MB_ICONERROR);
        return result;
    }
    
    g_controller = controller;
    ICoreWebView2Controller_AddRef(g_controller);
    
    // Get WebView
    HRESULT hr = ICoreWebView2Controller_get_CoreWebView2(g_controller, &g_webview);
    DebugLog(L"get_CoreWebView2: result=0x%08X, webview=%p", hr, g_webview);
    
    if (FAILED(hr) || !g_webview) {
        MessageBox(g_hwnd, L"Failed to get CoreWebView2", APP_NAME, MB_ICONERROR);
        return hr;
    }
    
    // Register accelerator key handler for Ctrl+O
    AcceleratorKeyPressedHandler *accelHandler = (AcceleratorKeyPressedHandler*)malloc(sizeof(AcceleratorKeyPressedHandler));
    accelHandler->lpVtbl = &g_accelKeyHandlerVtbl;
    accelHandler->refCount = 1;
    EventRegistrationToken token;
    ICoreWebView2Controller_add_AcceleratorKeyPressed(g_controller, 
        (ICoreWebView2AcceleratorKeyPressedEventHandler*)accelHandler, &token);
    
    // Resize to fill window
    RECT bounds;
    GetClientRect(g_hwnd, &bounds);
    ICoreWebView2Controller_put_Bounds(g_controller, bounds);
    
    // Show the webview
    ICoreWebView2Controller_put_IsVisible(g_controller, TRUE);
    
    // Mark as ready
    g_webviewReady = TRUE;
    DebugLog(L"WebView2 READY!");
    
    // Check for pending file
    if (g_pendingFile[0]) {
        DebugLog(L"Loading pending file: %s", g_pendingFile);
        LoadPDF(g_pendingFile);
        g_pendingFile[0] = 0;
    } else {
        // Show minimal welcome page (logo loads async for speed)
        WCHAR html[24000];
        swprintf_s(html, 24000,
            L"<html><head><style>"
            L"*{margin:0;padding:0}body{display:flex;justify-content:center;align-items:center;height:100vh;font-family:'Segoe UI',sans-serif;background:#667eea}"
            L".c{background:#fff;padding:50px 70px;border-radius:12px;text-align:center}"
            L"h1{font-weight:300;font-size:32px;color:#333}p{color:#666;font-size:15px;margin-top:12px}"
            L"img{height:80px;margin-bottom:16px;opacity:0;transition:opacity .2s}img.v{opacity:1}"
            L"</style></head><body><div class='c'>"
            L"<img id='l' src='%s' onload='this.className=\"v\"'/>"
            L"<h1>Ocecco PDF Viewer</h1>"
            L"<p>Drop PDF here or press <b>Ctrl+O</b></p>"
            L"</div></body></html>",
            LOGO_DATA_URL);
        ICoreWebView2_NavigateToString(g_webview, html);
    }
    
    return S_OK;
}

// Environment creation callback  
static HRESULT STDMETHODCALLTYPE EnvHandler_Invoke(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This,
    HRESULT result,
    ICoreWebView2Environment *env)
{
    (void)This;
    
    DebugLog(L"EnvHandler_Invoke: result=0x%08X, env=%p, g_hwnd=%p", result, env, g_hwnd);
    
    if (FAILED(result) || !env) {
        MessageBox(g_hwnd, L"Failed to create WebView2 environment.\n\nPlease ensure Microsoft Edge WebView2 Runtime is installed.\nDownload from: https://developer.microsoft.com/en-us/microsoft-edge/webview2/", APP_NAME, MB_ICONERROR);
        return result;
    }
    
    g_environment = env;
    ICoreWebView2Environment_AddRef(g_environment);
    
    // Create controller - g_hwnd must be valid at this point
    ControllerCompletedHandler *ctrlHandler = (ControllerCompletedHandler*)malloc(sizeof(ControllerCompletedHandler));
    ctrlHandler->lpVtbl = &g_ctrlHandlerVtbl;
    ctrlHandler->refCount = 1;
    
    DebugLog(L"Creating controller with hwnd=%p", g_hwnd);
    HRESULT hr = ICoreWebView2Environment_CreateCoreWebView2Controller(env, g_hwnd,
        (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlHandler);
    DebugLog(L"CreateCoreWebView2Controller returned: 0x%08X", hr);
    
    return S_OK;
}

// Initialize WebView2
static void InitWebView2(void) {
    DebugLog(L"InitWebView2 called, g_initStarted=%d, g_hwnd=%p", g_initStarted, g_hwnd);
    
    if (g_initStarted) return;
    g_initStarted = TRUE;
    
    EnvironmentCompletedHandler *envHandler = (EnvironmentCompletedHandler*)malloc(sizeof(EnvironmentCompletedHandler));
    envHandler->lpVtbl = &g_envHandlerVtbl;
    envHandler->refCount = 1;
    
    // Get temp folder for WebView2 user data
    WCHAR userDataFolder[MAX_PATH];
    GetTempPathW(MAX_PATH, userDataFolder);
    wcscat_s(userDataFolder, MAX_PATH, L"OceccoPDFViewer_WebView2");
    
    DebugLog(L"User data folder: %s", userDataFolder);
    
    // Create WebView2 environment
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(NULL, userDataFolder, NULL,
        (ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envHandler);
    
    DebugLog(L"CreateCoreWebView2EnvironmentWithOptions returned: 0x%08X", hr);
    
    if (FAILED(hr)) {
        MessageBox(g_hwnd, L"Failed to initialize WebView2.\n\nPlease ensure Microsoft Edge is installed.", APP_NAME, MB_ICONERROR);
    }
}

// URL encode a path for file:// URL
static void UrlEncodePath(const WCHAR *path, WCHAR *encoded, size_t encodedSize) {
    size_t j = 0;
    for (size_t i = 0; path[i] && j < encodedSize - 4; i++) {
        WCHAR c = path[i];
        if (c == L'\\') {
            encoded[j++] = L'/';
        } else if (c == L' ') {
            encoded[j++] = L'%';
            encoded[j++] = L'2';
            encoded[j++] = L'0';
        } else if (c == L'#') {
            encoded[j++] = L'%';
            encoded[j++] = L'2';
            encoded[j++] = L'3';
        } else if (c == L'%') {
            encoded[j++] = L'%';
            encoded[j++] = L'2';
            encoded[j++] = L'5';
        } else {
            encoded[j++] = c;
        }
    }
    encoded[j] = 0;
}

// Load PDF file
static void LoadPDF(const WCHAR *filepath) {
    DebugLog(L"LoadPDF called: %s", filepath);
    DebugLog(L"g_webviewReady=%d, g_webview=%p", g_webviewReady, g_webview);
    
    if (!g_webviewReady || !g_webview) {
        // WebView not ready yet, save for later
        DebugLog(L"WebView not ready, saving as pending");
        wcscpy_s(g_pendingFile, MAX_PATH, filepath);
        return;
    }
    
    // Check if file exists
    if (GetFileAttributesW(filepath) == INVALID_FILE_ATTRIBUTES) {
        DebugLog(L"File not found!");
        MessageBox(g_hwnd, L"File does not exist", APP_NAME, MB_ICONERROR);
        return;
    }
    
    wcscpy_s(g_filepath, MAX_PATH, filepath);
    
    // Create file:// URL with proper encoding
    WCHAR encodedPath[MAX_PATH * 3];
    UrlEncodePath(filepath, encodedPath, MAX_PATH * 3);
    
    WCHAR url[MAX_PATH * 3 + 32];
    swprintf_s(url, MAX_PATH * 3 + 32, L"file:///%s", encodedPath);
    
    DebugLog(L"Navigating to: %s", url);
    
    HRESULT hr = ICoreWebView2_Navigate(g_webview, url);
    DebugLog(L"Navigate returned: 0x%08X", hr);
    
    if (FAILED(hr)) {
        WCHAR errMsg[256];
        swprintf_s(errMsg, 256, L"Failed to open PDF file.\nError: 0x%08X", hr);
        MessageBox(g_hwnd, errMsg, APP_NAME, MB_ICONERROR);
        return;
    }
    
    // Update title
    WCHAR title[MAX_PATH + 64];
    const WCHAR *filename = wcsrchr(filepath, L'\\');
    filename = filename ? filename + 1 : filepath;
    swprintf_s(title, MAX_PATH + 64, L"%s - %s", filename, APP_NAME);
    SetWindowText(g_hwnd, title);
}

// Open file dialog
static void OpenFileDialog(HWND hwnd) {
    DebugLog(L"OpenFileDialog called");
    
    WCHAR filepath[MAX_PATH] = {0};
    
    OPENFILENAME ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"PDF Files (*.pdf)\0*.pdf\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = filepath;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = L"pdf";
    
    if (GetOpenFileName(&ofn)) {
        DebugLog(L"File selected: %s", filepath);
        LoadPDF(filepath);
    } else {
        DebugLog(L"File dialog cancelled or error");
    }
}

// Create menu
static HMENU CreateAppMenu(void) {
    HMENU hMenu = CreateMenu();
    HMENU hFileMenu = CreatePopupMenu();
    
    AppendMenu(hFileMenu, MF_STRING, ID_FILE_OPEN, L"&Open\tCtrl+O");
    AppendMenu(hFileMenu, MF_SEPARATOR, 0, NULL);
    AppendMenu(hFileMenu, MF_STRING, ID_FILE_EXIT, L"E&xit");
    AppendMenu(hMenu, MF_POPUP, (UINT_PTR)hFileMenu, L"&File");
    
    return hMenu;
}

// Create accelerator table
static HACCEL CreateAppAccelerators(void) {
    ACCEL accel[] = {
        { FCONTROL | FVIRTKEY, 'O', ID_FILE_OPEN },
    };
    return CreateAcceleratorTable(accel, 1);
}

// Window procedure
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        DebugLog(L"WM_CREATE hwnd=%p", hwnd);
        DragAcceptFiles(hwnd, TRUE);
        return 0;
        
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        if (g_controller) {
            ICoreWebView2Controller_put_Bounds(g_controller, rc);
        }
        return 0;
    }
    
    case WM_DROPFILES: {
        HDROP hDrop = (HDROP)wParam;
        WCHAR filepath[MAX_PATH];
        if (DragQueryFile(hDrop, 0, filepath, MAX_PATH)) {
            DebugLog(L"File dropped: %s", filepath);
            WCHAR *ext = wcsrchr(filepath, L'.');
            if (ext && _wcsicmp(ext, L".pdf") == 0) {
                LoadPDF(filepath);
            } else {
                MessageBox(hwnd, L"Please drop a PDF file", APP_NAME, MB_ICONWARNING);
            }
        }
        DragFinish(hDrop);
        return 0;
    }
    
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_FILE_OPEN: 
            DebugLog(L"WM_COMMAND: ID_FILE_OPEN");
            OpenFileDialog(hwnd); 
            break;
        case ID_FILE_EXIT: 
            PostMessage(hwnd, WM_CLOSE, 0, 0); 
            break;
        }
        return 0;
    
    case WM_SETFOCUS:
        if (g_controller) {
            ICoreWebView2Controller_MoveFocus(g_controller, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        }
        return 0;
    
    case WM_COPYDATA: {
        COPYDATASTRUCT *cds = (COPYDATASTRUCT*)lParam;
        if (cds->dwData == COPYDATA_FILEPATH && cds->lpData) {
            WCHAR *filepath = (WCHAR*)cds->lpData;
            DebugLog(L"WM_COPYDATA received: %s", filepath);
            WCHAR *ext = wcsrchr(filepath, L'.');
            if (ext && _wcsicmp(ext, L".pdf") == 0) {
                if (g_webviewReady) {
                    LoadPDF(filepath);
                } else {
                    wcscpy_s(g_pendingFile, MAX_PATH, filepath);
                }
            }
            // Bring window to front
            SetForegroundWindow(hwnd);
            if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
        }
        return TRUE;
    }
        
    case WM_DESTROY:
        DebugLog(L"WM_DESTROY");
        if (g_webview) {
            ICoreWebView2_Release(g_webview);
            g_webview = NULL;
        }
        if (g_controller) {
            ICoreWebView2Controller_Release(g_controller);
            g_controller = NULL;
        }
        if (g_environment) {
            ICoreWebView2Environment_Release(g_environment);
            g_environment = NULL;
        }
        PostQuitMessage(0);
        return 0;
    }
    
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

// Entry point
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    
    // Single instance check - if another instance exists, send file to it
    HANDLE hMutex = OpenMutexW(MUTEX_ALL_ACCESS, FALSE, APP_MUTEX);
    if (hMutex) {
        // Mutex exists - another instance is running
        CloseHandle(hMutex);
        HWND existingWnd = FindWindowW(APP_CLASS, NULL);
        if (existingWnd) {
            if (lpCmdLine && lpCmdLine[0]) {
                WCHAR filepath[MAX_PATH] = {0};
                if (lpCmdLine[0] == L'"') {
                    wcscpy_s(filepath, MAX_PATH, lpCmdLine + 1);
                    WCHAR *quote = wcschr(filepath, L'"');
                    if (quote) *quote = 0;
                } else {
                    wcscpy_s(filepath, MAX_PATH, lpCmdLine);
                }
                COPYDATASTRUCT cds = {0};
                cds.dwData = COPYDATA_FILEPATH;
                cds.cbData = (DWORD)((wcslen(filepath) + 1) * sizeof(WCHAR));
                cds.lpData = filepath;
                SendMessageW(existingWnd, WM_COPYDATA, 0, (LPARAM)&cds);
            }
            SetForegroundWindow(existingWnd);
            if (IsIconic(existingWnd)) ShowWindow(existingWnd, SW_RESTORE);
        }
        return 0;
    }
    // Create mutex for this instance
    hMutex = CreateMutexW(NULL, FALSE, APP_MUTEX);
    
    g_hInstance = hInstance;
    
    DebugLog(L"=== Ocecco PDF Viewer Starting ===");
    
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    DebugLog(L"CoInitializeEx: 0x%08X", hr);
    
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_APP_ICON));
    wc.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_APP_ICON));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = APP_CLASS;
    RegisterClassEx(&wc);
    
    g_hwnd = CreateWindowEx(WS_EX_ACCEPTFILES, APP_CLASS, APP_NAME,
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1200, 900,
        NULL, CreateAppMenu(), hInstance, NULL);
    
    DebugLog(L"Window created, g_hwnd=%p", g_hwnd);
    
    // Start WebView2 initialization immediately (async, runs while window displays)
    InitWebView2();
    
    // Handle command line file
    if (lpCmdLine && lpCmdLine[0]) {
        DebugLog(L"Command line: %s", lpCmdLine);
        if (lpCmdLine[0] == L'"') {
            wcscpy_s(g_pendingFile, MAX_PATH, lpCmdLine + 1);
            WCHAR *quote = wcschr(g_pendingFile, L'"');
            if (quote) *quote = 0;
        } else {
            wcscpy_s(g_pendingFile, MAX_PATH, lpCmdLine);
        }
        DebugLog(L"Pending file: %s", g_pendingFile);
    }
    
    HACCEL hAccel = CreateAppAccelerators();
    
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);
    
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (!TranslateAccelerator(g_hwnd, hAccel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    
    DebugLog(L"=== Ocecco PDF Viewer Exiting ===");
    DestroyAcceleratorTable(hAccel);
    CoUninitialize();
    return (int)msg.wParam;
}
