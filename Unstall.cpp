#define _WIN32_WINNT 0x0600
#include "starlight_ui.h"

#include <shlobj.h>
#include <shellapi.h>
#include <string>
#include <cwchar>
#include "resource_installer.h"

namespace {

const wchar_t kRegKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Starlight CodeClient";
const wchar_t kWndClass[] = L"StarlightCodeClientUninstallWnd";
const wchar_t kTitle[] = L"卸载 Starlight CodeClient";

HINSTANCE g_hinst = nullptr;
HWND g_hwnd = nullptr;
HWND g_ok = nullptr;
HWND g_cancel = nullptr;
HFONT g_font = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_buttonFont = nullptr;
int g_dpi = 96;
int g_phase = 0;
bool g_busy = false;
bool g_done = false;
std::wstring g_ownPath;
std::wstring g_ownDir;
std::wstring g_status = L"等待确认。";
COLORREF g_statusColor = RGB(185, 200, 255);

int S(int v) { return slui::Scale(v, g_dpi); }

bool FileExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring ModulePath() {
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    if (n == 0 || n >= 32768) return L"";
    return std::wstring(buf, n);
}

std::wstring DirOf(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L"";
    if (pos == 2 && path[1] == L':') return path.substr(0, 3);
    return path.substr(0, pos);
}

bool IsSilent() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false;
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            if (_wcsicmp(argv[i], L"/S") == 0 || _wcsicmp(argv[i], L"-S") == 0) {
                silent = true;
                break;
            }
        }
        LocalFree(argv);
    }
    return silent;
}

void RemoveShortcuts() {
    wchar_t buf[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr,
                                   SHGFP_TYPE_CURRENT, buf))) {
        DeleteFileW((std::wstring(buf) + L"\\Starlight CodeClient.lnk").c_str());
    }
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr,
                                   SHGFP_TYPE_CURRENT, buf))) {
        std::wstring folder = std::wstring(buf) + L"\\Starlight CodeClient";
        DeleteFileW((folder + L"\\Starlight CodeClient.lnk").c_str());
        DeleteFileW((folder + L"\\卸载 Starlight CodeClient.lnk").c_str());
        RemoveDirectoryW(folder.c_str());
    }
}

// Removes shortcuts, registry entry and installed files, then schedules
// delayed self-deletion of this executable.
bool RemoveApp(std::wstring& error) {
    RemoveShortcuts();
    RegDeleteTreeW(HKEY_CURRENT_USER, kRegKey);

    const bool looksLikeInstall =
        FileExists(g_ownDir + L"\\main.exe") || FileExists(g_ownDir + L"\\splash.exe");
    const std::wstring selfInDir = g_ownDir + L"\\Unstall.exe";
    const bool selfIsInDir = _wcsicmp(g_ownPath.c_str(), selfInDir.c_str()) == 0;

    if (looksLikeInstall) {
        const wchar_t* names[] = {L"main.exe", L"splash.exe", L"Unstall.exe"};
        for (const wchar_t* name : names) {
            std::wstring path = g_ownDir + L"\\" + name;
            if (!FileExists(path)) continue;
            if (selfIsInDir && _wcsicmp(path.c_str(), g_ownPath.c_str()) == 0) continue;
            if (!DeleteFileW(path.c_str())) {
                error = L"无法删除文件：\n" + path;
                return false;
            }
        }
    }

    std::wstring params = L"/c ping -n 3 127.0.0.1 >nul & del /f /q \"" +
                          g_ownPath + L"\"";
    if ((looksLikeInstall || selfIsInDir) && g_ownDir.size() > 3) {
        params += L" & rmdir \"" + g_ownDir + L"\"";
    }
    params += L" >nul 2>&1";

    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    ShellExecuteW(nullptr, L"open", L"cmd.exe", params.c_str(),
                  temp[0] ? temp : L"C:\\", SW_HIDE);
    return true;
}

HWND MakeCtrl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style,
              DWORD exStyle, int x, int y, int w, int h, int id, HFONT font) {
    HWND ctrl = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style,
                                S(x), S(y), S(w), S(h), parent,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                g_hinst, nullptr);
    if (ctrl && font) {
        SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return ctrl;
}

void PaintMain(HWND hwnd, HDC target) {
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    const int w = rc.right;
    const int h = rc.bottom;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    slui::FillGradient(mem, rc, RGB(11, 10, 36), RGB(42, 18, 62), true);

    slui::DrawStar(mem, w - S(60), S(50), S(38), S(16), 5, g_phase * 0.012f,
                   RGB(88, 58, 140));
    slui::DrawStar(mem, S(42), S(42), S(9), S(4), 5, -g_phase * 0.020f,
                   RGB(120, 80, 170));
    slui::DrawStar(mem, w - S(140), S(26), S(6), S(2), 5, g_phase * 0.030f,
                   slui::CycleColor(static_cast<float>(g_phase) / 255.0f));

    slui::DrawGradientText(mem, kTitle, S(20), S(16), w - S(40), S(44),
                           g_titleFont, g_phase, 0, g_dpi);

    RECT line = {S(20), S(74), w - S(20), S(76)};
    slui::FillGradient(mem, line,
                       slui::CycleColor(static_cast<float>(g_phase) / 255.0f + 0.10f),
                       slui::CycleColor(static_cast<float>(g_phase) / 255.0f + 0.60f),
                       false);

    slui::DrawLabel(mem, L"确定要卸载 Starlight CodeClient 吗？",
                    RECT{S(20), S(88), w - S(20), S(114)}, g_font,
                    RGB(240, 242, 255),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    slui::DrawLabel(mem,
                    L"将删除桌面和开始菜单快捷方式、注册表卸载项以及安装的程序文件。",
                    RECT{S(20), S(122), w - S(20), S(148)}, g_font,
                    RGB(175, 188, 235),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    slui::DrawLabel(mem, L"此操作不可撤销。",
                    RECT{S(20), S(154), w - S(20), S(180)}, g_font,
                    RGB(255, 165, 175),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    slui::DrawLabel(mem, g_status,
                    RECT{S(20), S(188), w - S(20), S(252)}, g_font,
                    g_statusColor,
                    DT_LEFT | DT_TOP | DT_WORDBREAK);

    BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void CreateControls(HWND hwnd) {
    g_font = slui::MakeFont(10, false, g_dpi);
    g_titleFont = slui::MakeFont(22, true, g_dpi);
    g_buttonFont = slui::MakeFont(10, true, g_dpi);

    g_ok = MakeCtrl(hwnd, L"BUTTON", L"确认卸载", BS_OWNERDRAW | WS_TABSTOP, 0,
                    161, 270, 140, 36, IDOK, g_buttonFont);
    g_cancel = MakeCtrl(hwnd, L"BUTTON", L"取消", BS_OWNERDRAW | WS_TABSTOP, 0,
                        313, 270, 86, 36, IDCANCEL, g_font);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwnd = hwnd;
            CreateControls(hwnd);
            if (!g_ok || !g_cancel) {
                MessageBoxW(hwnd, L"无法创建卸载界面控件。", kTitle,
                            MB_OK | MB_ICONERROR);
                return -1;
            }
            SetTimer(hwnd, 1, 40, nullptr);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            PaintMain(hwnd, dc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_TIMER:
            if (wp == 1) {
                g_phase = (g_phase + 4) & 255;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (wp == 2) {
                DestroyWindow(hwnd);
            }
            return 0;

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT* dis =
                reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (!dis) break;
            if (dis->CtlID == IDOK) {
                slui::DrawOwnerButton(dis, g_buttonFont, true,
                                      RGB(239, 68, 68), RGB(236, 72, 153));
            } else {
                slui::DrawOwnerButton(dis, g_font, false, 0, 0);
            }
            return TRUE;
        }

        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDOK && !g_busy && !g_done) {
                g_busy = true;
                EnableWindow(g_ok, FALSE);
                EnableWindow(g_cancel, FALSE);
                InvalidateRect(g_ok, nullptr, TRUE);
                InvalidateRect(g_cancel, nullptr, TRUE);
                g_status = L"正在卸载，请稍候...";
                g_statusColor = RGB(190, 205, 255);
                InvalidateRect(hwnd, nullptr, FALSE);
                UpdateWindow(hwnd);

                std::wstring error;
                if (RemoveApp(error)) {
                    g_done = true;
                    g_status = L"卸载完成，正在关闭...";
                    g_statusColor = RGB(110, 235, 170);
                    SetTimer(hwnd, 2, 1400, nullptr);
                } else {
                    g_busy = false;
                    EnableWindow(g_ok, TRUE);
                    EnableWindow(g_cancel, TRUE);
                    InvalidateRect(g_ok, nullptr, TRUE);
                    InvalidateRect(g_cancel, nullptr, TRUE);
                    g_status = L"卸载失败：" + error +
                               L"\n请关闭正在运行的程序后重试。";
                    g_statusColor = RGB(255, 145, 155);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                UpdateWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL && !g_busy) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            if (g_busy) return 0;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 2);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    g_hinst = hInstance;
    g_dpi = slui::GetSystemDpi();

    g_ownPath = ModulePath();
    g_ownDir = DirOf(g_ownPath);
    while (g_ownDir.size() > 3 && g_ownDir.back() == L'\\') {
        g_ownDir.pop_back();
    }
    const bool silent = IsSilent();

    if (g_ownPath.empty() || g_ownDir.empty()) {
        if (!silent) {
            MessageBoxW(nullptr, L"无法确定卸载程序所在位置。", kTitle,
                        MB_OK | MB_ICONERROR);
        }
        return 1;
    }

    if (silent) {
        std::wstring error;
        return RemoveApp(error) ? 0 : 1;
    }

    slui::ShowSplash(hInstance, L"正在启动卸载程序", g_dpi, 1400);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    wc.lpszClassName = kWndClass;

    if (!RegisterClassExW(&wc)) return 1;

    const DWORD style =
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    const DWORD exStyle = WS_EX_CONTROLPARENT;
    RECT wr = {0, 0, S(560), S(330)};
    AdjustWindowRectEx(&wr, style, FALSE, exStyle);
    const int winW = wr.right - wr.left;
    const int winH = wr.bottom - wr.top;
    const int scrW = GetSystemMetrics(SM_CXSCREEN);
    const int scrH = GetSystemMetrics(SM_CYSCREEN);
    int px = (scrW - winW) / 2;
    int py = (scrH - winH) / 2;
    if (px < 0) px = 0;
    if (py < 0) py = 0;

    HWND hwnd = CreateWindowExW(exStyle, kWndClass, kTitle, style, px, py, winW,
                                winH, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return 1;

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}
