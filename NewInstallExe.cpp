#define _WIN32_WINNT 0x0600
#include "starlight_ui.h"

#include <shlobj.h>
#include <shlguid.h>
#include <shellapi.h>
#include <objbase.h>
#include <string>
#include <cwchar>
#include "resource_installer.h"

namespace {

const wchar_t kAppName[] = L"Starlight CodeClient";
const wchar_t kAppVersion[] = L"1.1";
const wchar_t kUninstallKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Starlight CodeClient";
const wchar_t kWndClass[] = L"StarlightCodeClientInstallerWnd";
const wchar_t kSetupTitle[] = L"Starlight CodeClient 安装程序";

const int IDC_EDIT_PATH = 1001;
const int IDC_BTN_BROWSE = 1002;

HINSTANCE g_hinst = nullptr;
HWND g_hwnd = nullptr;
HWND g_edit = nullptr;
HWND g_browse = nullptr;
HWND g_install = nullptr;
HWND g_cancel = nullptr;
HFONT g_font = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_buttonFont = nullptr;
HBRUSH g_editBrush = nullptr;
int g_dpi = 96;
int g_phase = 0;
int g_progress = 0;
bool g_busy = false;
std::wstring g_status = L"准备就绪。";

int S(int v) { return slui::Scale(v, g_dpi); }

std::wstring Trim(const std::wstring& s) {
    size_t a = 0;
    size_t b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) {
        ++a;
    }
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' ||
                     s[b - 1] == L'\n')) {
        --b;
    }
    return s.substr(a, b - a);
}

std::wstring FullPath(const std::wstring& in) {
    if (in.empty()) return L"";
    wchar_t buf[32768];
    DWORD n = GetFullPathNameW(in.c_str(), 32768, buf, nullptr);
    std::wstring out = (n > 0 && n < 32768) ? std::wstring(buf, n) : in;
    while (out.size() > 3 && out.back() == L'\\') {
        out.pop_back();
    }
    return out;
}

bool FileExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool EnsureDirectory(const std::wstring& dir) {
    if (dir.empty()) return false;
    DWORD a = GetFileAttributesW(dir.c_str());
    if (a != INVALID_FILE_ATTRIBUTES) {
        return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }
    int r = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    if (r != ERROR_SUCCESS && r != ERROR_ALREADY_EXISTS && r != ERROR_FILE_EXISTS) {
        return false;
    }
    a = GetFileAttributesW(dir.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring DefaultInstallDir() {
    wchar_t buf[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr,
                                   SHGFP_TYPE_CURRENT, buf))) {
        return std::wstring(buf) + L"\\StarlightCodeClient";
    }
    return L"C:\\StarlightCodeClient";
}

bool GetFolder(int csidl, std::wstring& out) {
    wchar_t buf[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, SHGFP_TYPE_CURRENT, buf))) {
        return false;
    }
    out = buf;
    return true;
}

DWORD ResourceSize(int id) {
    HRSRC hr = FindResourceW(g_hinst, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hr) return 0;
    return SizeofResource(g_hinst, hr);
}

bool WriteResourceToFile(int id, const std::wstring& path) {
    HRSRC hr = FindResourceW(g_hinst, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hr) return false;
    DWORD size = SizeofResource(g_hinst, hr);
    if (size == 0) return false;
    HGLOBAL hg = LoadResource(g_hinst, hr);
    if (!hg) return false;
    const BYTE* data = static_cast<const BYTE*>(LockResource(hg));
    if (!data) return false;

    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    bool ok = true;
    DWORD total = 0;
    while (total < size) {
        DWORD written = 0;
        if (!WriteFile(file, data + total, size - total, &written, nullptr) ||
            written == 0) {
            ok = false;
            break;
        }
        total += written;
    }
    CloseHandle(file);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}

bool CreateLink(const std::wstring& linkPath, const std::wstring& target,
                const std::wstring& args, const std::wstring& workDir,
                const std::wstring& iconPath, const wchar_t* desc, int iconIndex) {
    IShellLinkW* link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void**>(&link));
    if (FAILED(hr) || !link) return false;

    link->SetPath(target.c_str());
    link->SetArguments(args.c_str());
    link->SetWorkingDirectory(workDir.c_str());
    link->SetDescription(desc);
    link->SetIconLocation(iconPath.c_str(), iconIndex);

    IPersistFile* file = nullptr;
    bool ok = false;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile,
                                       reinterpret_cast<void**>(&file))) &&
        file) {
        ok = SUCCEEDED(file->Save(linkPath.c_str(), TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

bool CreateShortcuts(const std::wstring& dir) {
    std::wstring appExe = dir + L"\\splash.exe";
    std::wstring unExe = dir + L"\\Unstall.exe";

    std::wstring desktop;
    std::wstring programs;
    if (!GetFolder(CSIDL_DESKTOPDIRECTORY, desktop)) return false;
    if (!GetFolder(CSIDL_PROGRAMS, programs)) return false;

    if (!CreateLink(desktop + L"\\Starlight CodeClient.lnk", appExe, L"", dir,
                    unExe, L"Starlight CodeClient", 0)) {
        return false;
    }

    std::wstring startMenuDir = programs + L"\\Starlight CodeClient";
    if (!EnsureDirectory(startMenuDir)) return false;

    if (!CreateLink(startMenuDir + L"\\Starlight CodeClient.lnk", appExe, L"", dir,
                    unExe, L"Starlight CodeClient", 0)) {
        return false;
    }
    if (!CreateLink(startMenuDir + L"\\卸载 Starlight CodeClient.lnk", unExe, L"", dir,
                    unExe, L"卸载 Starlight CodeClient", 0)) {
        return false;
    }
    return true;
}

bool SetRegString(HKEY key, const wchar_t* name, const std::wstring& value) {
    DWORD cb = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    return RegSetValueExW(key, name, 0, REG_SZ,
                          reinterpret_cast<const BYTE*>(value.c_str()),
                          cb) == ERROR_SUCCESS;
}

bool SetRegDword(HKEY key, const wchar_t* name, DWORD value) {
    return RegSetValueExW(key, name, 0, REG_DWORD,
                          reinterpret_cast<const BYTE*>(&value),
                          sizeof(value)) == ERROR_SUCCESS;
}

bool WriteUninstallRegistry(const std::wstring& dir, DWORD sizeKB) {
    HKEY key = nullptr;
    LONG r = RegCreateKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, nullptr,
                             REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &key,
                             nullptr);
    if (r != ERROR_SUCCESS || !key) return false;

    std::wstring uninstaller = dir + L"\\Unstall.exe";
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t date[16] = {};
    std::swprintf(date, 16, L"%04u%02u%02u",
                  static_cast<unsigned>(st.wYear),
                  static_cast<unsigned>(st.wMonth),
                  static_cast<unsigned>(st.wDay));

    bool ok = true;
    ok = ok && SetRegString(key, L"DisplayName", kAppName);
    ok = ok && SetRegString(key, L"DisplayVersion", kAppVersion);
    ok = ok && SetRegString(key, L"Publisher", L"Starlight");
    ok = ok && SetRegString(key, L"InstallLocation", dir);
    ok = ok && SetRegString(key, L"DisplayIcon", dir + L"\\Unstall.exe");
    ok = ok && SetRegString(key, L"UninstallString", L"\"" + uninstaller + L"\"");
    ok = ok && SetRegString(key, L"QuietUninstallString",
                            L"\"" + uninstaller + L"\" /S");
    ok = ok && SetRegString(key, L"InstallDate", date);
    ok = ok && SetRegDword(key, L"NoModify", 1);
    ok = ok && SetRegDword(key, L"NoRepair", 1);
    ok = ok && SetRegDword(key, L"EstimatedSize", sizeKB);

    RegCloseKey(key);
    return ok;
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

void SetStatus(const wchar_t* text, int percent) {
    g_status = text;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    g_progress = percent;
    if (g_hwnd) {
        InvalidateRect(g_hwnd, nullptr, FALSE);
        UpdateWindow(g_hwnd);
    }
}

void SetBusy(bool busy) {
    g_busy = busy;
    EnableWindow(g_edit, !busy);
    EnableWindow(g_browse, !busy);
    EnableWindow(g_install, !busy);
    EnableWindow(g_cancel, !busy);
    SetWindowTextW(g_install, busy ? L"正在安装..." : L"开始安装");
    InvalidateRect(g_browse, nullptr, TRUE);
    InvalidateRect(g_install, nullptr, TRUE);
    InvalidateRect(g_cancel, nullptr, TRUE);
    UpdateWindow(g_install);
    UpdateWindow(g_browse);
    UpdateWindow(g_cancel);
}

void ErrorBox(const std::wstring& msg) {
    MessageBoxW(g_hwnd, msg.c_str(), kSetupTitle, MB_OK | MB_ICONERROR);
}

void DoBrowse() {
    wchar_t display[MAX_PATH] = {};
    BROWSEINFOW bi = {};
    bi.hwndOwner = g_hwnd;
    bi.pszDisplayName = display;
    bi.lpszTitle = L"选择 Starlight CodeClient 的安装文件夹";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;

    wchar_t path[MAX_PATH] = {};
    if (SHGetPathFromIDListW(pidl, path)) {
        SetWindowTextW(g_edit, path);
    }
    CoTaskMemFree(pidl);
}

void DoInstall() {
    wchar_t buf[1024] = {};
    GetWindowTextW(g_edit, buf, 1024);
    std::wstring dir = FullPath(Trim(buf));

    if (dir.empty() || dir.size() <= 3) {
        ErrorBox(L"请输入有效的安装文件夹。");
        SetFocus(g_edit);
        return;
    }

    DWORD attr = GetFileAttributesW(dir.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        ErrorBox(L"安装路径不是文件夹：\n" + dir);
        return;
    }

    std::wstring mainExe = dir + L"\\main.exe";
    std::wstring splashExe = dir + L"\\splash.exe";
    std::wstring unExe = dir + L"\\Unstall.exe";

    if (FileExists(mainExe)) {
        if (MessageBoxW(g_hwnd, L"该文件夹中已经存在 main.exe，是否覆盖安装？",
                        kSetupTitle, MB_YESNO | MB_ICONQUESTION) != IDYES) {
            return;
        }
    }

    SetWindowTextW(g_edit, dir.c_str());
    SetBusy(true);

    auto fail = [&](const std::wstring& msg) {
        SetBusy(false);
        SetStatus(L"安装失败。", 0);
        ErrorBox(msg);
    };

    SetStatus(L"正在创建安装文件夹...", 5);
    if (!EnsureDirectory(dir)) {
        fail(L"无法创建安装文件夹：\n" + dir);
        return;
    }

    SetStatus(L"正在安装 main.exe...", 25);
    if (!WriteResourceToFile(IDR_MAIN_EXE, mainExe)) {
        fail(L"无法写入文件：\n" + mainExe);
        return;
    }

    SetStatus(L"正在安装 splash.exe...", 45);
    if (!WriteResourceToFile(IDR_SPLASH_EXE, splashExe)) {
        fail(L"无法写入文件：\n" + splashExe);
        return;
    }

    SetStatus(L"正在安装卸载程序...", 62);
    if (!WriteResourceToFile(IDR_UNINSTALL_EXE, unExe)) {
        fail(L"无法写入文件：\n" + unExe);
        return;
    }

    SetStatus(L"正在创建桌面和开始菜单快捷方式...", 76);
    if (!CreateShortcuts(dir)) {
        fail(L"无法创建桌面或开始菜单快捷方式。");
        return;
    }

    SetStatus(L"正在写入卸载信息...", 90);
    DWORD sizeKB = (ResourceSize(IDR_MAIN_EXE) + ResourceSize(IDR_SPLASH_EXE) +
                    ResourceSize(IDR_UNINSTALL_EXE) + 1023) / 1024;
    if (!WriteUninstallRegistry(dir, sizeKB)) {
        fail(L"无法写入卸载注册表项。");
        return;
    }

    SetStatus(L"安装完成。", 100);
    SetBusy(false);

    if (MessageBoxW(g_hwnd,
                    L"Starlight CodeClient 安装完成。\n\n桌面和开始菜单快捷方式已创建。\n"
                    L"是否立即启动？",
                    kSetupTitle, MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        HINSTANCE r = ShellExecuteW(g_hwnd, L"open", splashExe.c_str(), nullptr,
                                    dir.c_str(), SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(r) <= 32) {
            ErrorBox(L"启动程序失败。");
        }
    }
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

    slui::FillGradient(mem, rc, RGB(11, 11, 36), RGB(32, 19, 76), true);

    // Decorative animated stars.
    slui::DrawStar(mem, w - S(58), S(52), S(38), S(16), 5, g_phase * 0.012f,
                   RGB(74, 64, 155));
    slui::DrawStar(mem, S(42), S(42), S(9), S(4), 5, -g_phase * 0.020f,
                   RGB(95, 85, 180));
    slui::DrawStar(mem, w - S(132), S(28), S(6), S(2), 5, g_phase * 0.030f,
                   slui::CycleColor(static_cast<float>(g_phase) / 255.0f));

    slui::DrawGradientText(mem, L"Starlight CodeClient 安装程序", S(20), S(16),
                           w - S(40), S(44), g_titleFont, g_phase, 0, g_dpi);
    slui::DrawLabel(mem,
                    L"选择安装位置，自动创建桌面和开始菜单快捷方式。",
                    RECT{S(20), S(62), w - S(20), S(84)}, g_font,
                    RGB(160, 178, 255),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT line = {S(20), S(86), w - S(20), S(88)};
    slui::FillGradient(mem, line,
                       slui::CycleColor(static_cast<float>(g_phase) / 255.0f + 0.10f),
                       slui::CycleColor(static_cast<float>(g_phase) / 255.0f + 0.60f),
                       false);

    RECT panel = {S(16), S(90), w - S(16), S(134)};
    slui::DrawPanel(mem, panel, RGB(26, 28, 70), RGB(95, 105, 205), S(12));
    slui::DrawLabel(mem, L"安装位置",
                    RECT{S(28), S(96), S(104), S(124)}, g_font,
                    RGB(225, 230, 255),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    slui::DrawLabel(mem,
                    L"仅安装到当前用户，无需管理员权限；可在“设置 > 应用”中卸载。",
                    RECT{S(20), S(144), w - S(20), S(166)}, g_font,
                    RGB(140, 155, 210),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    slui::DrawLabel(mem, g_status,
                    RECT{S(20), S(168), w - S(90), S(192)}, g_font,
                    RGB(195, 210, 255),
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    std::wstring pct = std::to_wstring(g_progress) + L"%";
    slui::DrawLabel(mem, pct,
                    RECT{w - S(86), S(168), w - S(20), S(192)}, g_font,
                    RGB(150, 210, 255),
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    RECT track = {S(20), S(202), w - S(20), S(218)};
    slui::DrawPanel(mem, track, RGB(20, 22, 56), RGB(82, 92, 175), S(8));
    const int innerL = track.left + 2;
    const int innerR = track.right - 2;
    const int innerT = track.top + 2;
    const int innerB = track.bottom - 2;
    int pctv = g_progress;
    if (pctv < 0) pctv = 0;
    if (pctv > 100) pctv = 100;
    const int fillR = innerL + static_cast<int>(
        static_cast<long long>(innerR - innerL) * pctv / 100);
    if (fillR > innerL + 1) {
        RECT fill = {innerL, innerT, fillR, innerB};
        COLORREF fc = slui::CycleColor(static_cast<float>(g_phase) / 255.0f);
        slui::DrawPanel(mem, fill, fc, fc, S(5));
    }
    if (g_busy && fillR - innerL > S(30)) {
        const int shineW = S(34);
        const int travel = fillR - innerL;
        if (travel > shineW) {
            const int sx = innerL + static_cast<int>(
                static_cast<long long>(g_phase % 256) * (travel - shineW) / 255);
            RECT shine = {sx, innerT, sx + shineW, innerB};
            COLORREF hi = slui::Lerp(
                slui::CycleColor(static_cast<float>(g_phase) / 255.0f),
                RGB(255, 255, 255), 0.55f);
            slui::DrawPanel(mem, shine, hi, hi, S(5));
        }
    }

    BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void CreateControls(HWND hwnd) {
    g_font = slui::MakeFont(10, false, g_dpi);
    g_titleFont = slui::MakeFont(22, true, g_dpi);
    g_buttonFont = slui::MakeFont(10, true, g_dpi);
    g_editBrush = CreateSolidBrush(RGB(22, 24, 60));

    g_edit = MakeCtrl(hwnd, L"EDIT", L"", ES_AUTOHSCROLL | ES_LEFT | WS_TABSTOP,
                      WS_EX_CLIENTEDGE, 108, 97, 348, 28, IDC_EDIT_PATH, g_font);
    g_browse = MakeCtrl(hwnd, L"BUTTON", L"浏览", BS_OWNERDRAW | WS_TABSTOP, 0,
                        462, 97, 64, 28, IDC_BTN_BROWSE, g_font);
    g_install = MakeCtrl(hwnd, L"BUTTON", L"开始安装", BS_OWNERDRAW | WS_TABSTOP,
                         0, 310, 274, 140, 36, IDOK, g_buttonFont);
    g_cancel = MakeCtrl(hwnd, L"BUTTON", L"退出", BS_OWNERDRAW | WS_TABSTOP, 0,
                        462, 274, 76, 36, IDCANCEL, g_font);

    std::wstring def = DefaultInstallDir();
    if (g_edit) SetWindowTextW(g_edit, def.c_str());
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwnd = hwnd;
            CreateControls(hwnd);
            if (!g_edit || !g_browse || !g_install || !g_cancel) {
                MessageBoxW(hwnd, L"无法创建安装界面控件。", kSetupTitle,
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
            }
            return 0;

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
            if (reinterpret_cast<HWND>(lp) == g_edit && g_editBrush) {
                HDC dc = reinterpret_cast<HDC>(wp);
                SetTextColor(dc, IsWindowEnabled(g_edit) ? RGB(235, 238, 255)
                                                         : RGB(150, 155, 185));
                SetBkColor(dc, RGB(22, 24, 60));
                return reinterpret_cast<LRESULT>(g_editBrush);
            }
            break;

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT* dis =
                reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (!dis) break;
            if (dis->CtlID == IDOK) {
                slui::DrawOwnerButton(dis, g_buttonFont, true,
                                      RGB(139, 92, 246), RGB(59, 130, 246));
            } else {
                slui::DrawOwnerButton(dis, g_font, false, 0, 0);
            }
            return TRUE;
        }

        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDOK && !g_busy) {
                DoInstall();
                return 0;
            }
            if (id == IDC_BTN_BROWSE && !g_busy) {
                DoBrowse();
                return 0;
            }
            if (id == IDCANCEL) {
                if (!g_busy) DestroyWindow(hwnd);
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
            if (g_editBrush) {
                DeleteObject(g_editBrush);
                g_editBrush = nullptr;
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    g_hinst = hInstance;
    g_dpi = slui::GetSystemDpi();

    const bool comInit = SUCCEEDED(CoInitializeEx(
        nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));

    // Startup animation: branded splash screen with fade-in / fade-out.
    slui::ShowSplash(hInstance, L"正在启动安装程序", g_dpi, 1800);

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

    if (!RegisterClassExW(&wc)) {
        if (comInit) CoUninitialize();
        return 1;
    }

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

    HWND hwnd = CreateWindowExW(exStyle, kWndClass, kSetupTitle, style, px, py,
                                winW, winH, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) {
        if (comInit) CoUninitialize();
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (comInit) CoUninitialize();
    return static_cast<int>(msg.wParam);
}
