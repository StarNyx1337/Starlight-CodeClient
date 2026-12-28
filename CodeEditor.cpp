#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <richedit.h>
#include <commdlg.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <unordered_set>
#include "resource.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "riched20.lib")

// ─── Constants ───────────────────────────────────────────────────────────────
#define IDC_EDITOR      101
#define IDC_LINENUM     102
#define IDC_STATUSBAR   103

#define IDM_NEW         1001
#define IDM_OPEN        1002
#define IDM_SAVE        1003
#define IDM_SAVEAS      1004
#define IDM_EXIT        1005
#define IDM_UNDO        1006
#define IDM_REDO        1007
#define IDM_CUT         1008
#define IDM_COPY        1009
#define IDM_PASTE       1010
#define IDM_SELALL      1011
#define IDM_FIND        1012
#define IDM_GOTOLINE    1013
#define IDM_WRAP        1014
#define IDM_ZOOMIN      1015
#define IDM_ZOOMOUT     1016

#define IDC_FIND_EDIT   2001
#define IDC_GOTO_EDIT   2002

#define LINENUM_WIDTH   50
#define TAB_SIZE        4
#define HIGHLIGHT_TIMER 1001

// ─── Colors ─────────────────────────────────────────────────────────────────
const COLORREF COL_KEYWORD    = RGB(0, 0, 200);
const COLORREF COL_STRING     = RGB(180, 0, 0);
const COLORREF COL_COMMENT    = RGB(0, 128, 0);
const COLORREF COL_PREPROC    = RGB(128, 0, 128);
const COLORREF COL_NUMBER     = RGB(0, 128, 128);
const COLORREF COL_DEFAULT    = RGB(0, 0, 0);
const COLORREF LINENUM_BG     = RGB(240, 240, 240);
const COLORREF LINENUM_TEXT   = RGB(140, 140, 140);
const COLORREF LINENUM_BORDER = RGB(220, 220, 220);

// ─── Keywords ───────────────────────────────────────────────────────────────
const std::unordered_set<std::string> keywords = {
    "auto", "break", "case", "catch", "char", "class", "const", "constexpr",
    "continue", "default", "delete", "do", "double", "else", "enum", "explicit",
    "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int",
    "long", "mutable", "namespace", "new", "noexcept", "nullptr", "operator",
    "override", "private", "protected", "public", "register", "return", "short",
    "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw",
    "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using",
    "virtual", "void", "volatile", "while",
    "include", "define", "undef", "ifdef", "ifndef", "endif", "pragma", "once"
};

// ─── Globals ────────────────────────────────────────────────────────────────
HINSTANCE g_hInst = nullptr;
HWND g_hWnd = nullptr, g_hEditor = nullptr, g_hLineNum = nullptr;
HFONT g_hFont = nullptr;
std::wstring g_filePath;
bool g_modified = false, g_wrap = false, g_isHighlighting = false, g_suppressChange = false;
int g_zoomLevel = 0;
const int BASE_FS = 11;
int GetFS() { return BASE_FS + g_zoomLevel; }

// ─── Forward ────────────────────────────────────────────────────────────────
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK LineNumProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK EditorSubclass(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
INT_PTR CALLBACK FindDlgProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK GotoDlgProc(HWND, UINT, WPARAM, LPARAM);
void DoHighlight();
void UpdateLineNumbers();
void UpdateStatusBar();
void UpdateTitle();
bool OpenFile(const wchar_t*);
bool SaveFile(const wchar_t*);
bool SaveFile();
void SetEditorFont();
void ZoomText(int);

// ─── Entry ──────────────────────────────────────────────────────────────────
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    g_hInst = hInst;
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    LoadLibraryW(L"riched20.dll");

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc; wc.hInstance = hInst;
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CEClass";
    wc.lpszMenuName = nullptr;
    RegisterClassExW(&wc);

    WNDCLASSEXW lnc = {};
    lnc.cbSize = sizeof(lnc); lnc.lpfnWndProc = LineNumProc;
    lnc.hInstance = hInst; lnc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    lnc.hbrBackground = CreateSolidBrush(LINENUM_BG);
    lnc.lpszClassName = L"LNClass";
    RegisterClassExW(&lnc);

    RECT rc = { 0, 0, 900, 650 };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, TRUE);
    g_hWnd = CreateWindowExW(0, L"CEClass", L"CodeEditor - C++ 代码编辑器",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst, nullptr);
    if (!g_hWnd) return 1;

    // Menu
    HMENU hm = CreateMenu();
    HMENU hf = CreatePopupMenu(), he = CreatePopupMenu(), hv = CreatePopupMenu();
    AppendMenuW(hf, MF_STRING, IDM_NEW, L"新建(&N)\tCtrl+N");
    AppendMenuW(hf, MF_STRING, IDM_OPEN, L"打开(&O)...\tCtrl+O");
    AppendMenuW(hf, MF_SEPARATOR, 0, 0);
    AppendMenuW(hf, MF_STRING, IDM_SAVE, L"保存(&S)\tCtrl+S");
    AppendMenuW(hf, MF_STRING, IDM_SAVEAS, L"另存为(&A)...");
    AppendMenuW(hf, MF_SEPARATOR, 0, 0);
    AppendMenuW(hf, MF_STRING, IDM_EXIT, L"退出(&X)");
    AppendMenuW(he, MF_STRING, IDM_UNDO, L"撤销(&U)\tCtrl+Z");
    AppendMenuW(he, MF_STRING, IDM_REDO, L"重做(&R)\tCtrl+Y");
    AppendMenuW(he, MF_SEPARATOR, 0, 0);
    AppendMenuW(he, MF_STRING, IDM_CUT, L"剪切(&T)\tCtrl+X");
    AppendMenuW(he, MF_STRING, IDM_COPY, L"复制(&C)\tCtrl+C");
    AppendMenuW(he, MF_STRING, IDM_PASTE, L"粘贴(&P)\tCtrl+V");
    AppendMenuW(he, MF_SEPARATOR, 0, 0);
    AppendMenuW(he, MF_STRING, IDM_SELALL, L"全选(&L)\tCtrl+A");
    AppendMenuW(he, MF_SEPARATOR, 0, 0);
    AppendMenuW(he, MF_STRING, IDM_FIND, L"查找(&F)...\tCtrl+F");
    AppendMenuW(he, MF_STRING, IDM_GOTOLINE, L"转到行(&G)...\tCtrl+G");
    AppendMenuW(hv, MF_STRING | (g_wrap ? MF_CHECKED : 0), IDM_WRAP, L"自动换行(&W)");
    AppendMenuW(hv, MF_SEPARATOR, 0, 0);
    AppendMenuW(hv, MF_STRING, IDM_ZOOMIN, L"放大(&I)\tCtrl++");
    AppendMenuW(hv, MF_STRING, IDM_ZOOMOUT, L"缩小(&O)\tCtrl+-");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hf, L"文件(&F)");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)he, L"编辑(&E)");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hv, L"视图(&V)");
    SetMenu(g_hWnd, hm);

    // Status bar
    CreateWindowW(STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0, g_hWnd, (HMENU)IDC_STATUSBAR, hInst, nullptr);

    // Line number gutter
    g_hLineNum = CreateWindowW(L"LNClass", nullptr,
        WS_CHILD | WS_VISIBLE, 0, 0, LINENUM_WIDTH, 0,
        g_hWnd, nullptr, hInst, nullptr);

    // Editor
    g_hEditor = CreateWindowExW(0, RICHEDIT_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL | ES_MULTILINE |
        ES_NOHIDESEL, 0, 0, 0, 0,
        g_hWnd, (HMENU)IDC_EDITOR, hInst, nullptr);

    SetWindowSubclass(g_hEditor, EditorSubclass, 0, 0);

    SendMessageW(g_hEditor, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_SCROLL);
    SendMessageW(g_hEditor, EM_SETUNDOLIMIT, 100, 0);
    SetEditorFont();

    int tab = TAB_SIZE * 4;
    SendMessageW(g_hEditor, EM_SETTABSTOPS, 1, (LPARAM)&tab);

    ShowWindow(g_hWnd, nShow);
    UpdateWindow(g_hWnd);
    SetFocus(g_hEditor);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

// ─── Font ───────────────────────────────────────────────────────────────────
void SetEditorFont() {
    if (g_hFont) DeleteObject(g_hFont);
    int size = GetFS();
    HDC hdc = GetDC(g_hEditor);
    int logSize = -MulDiv(size, GetDeviceCaps(hdc, LOGPIXELSY), 72);
    ReleaseDC(g_hEditor, hdc);
    g_hFont = CreateFontW(logSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (!g_hFont)
        g_hFont = CreateFontW(logSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Courier New");
    SendMessageW(g_hEditor, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    UpdateLineNumbers();
}

void ZoomText(int d) {
    int n = g_zoomLevel + d;
    if (n < -6) n = -6; if (n > 12) n = 12;
    if (n != g_zoomLevel) { g_zoomLevel = n; SetEditorFont(); UpdateStatusBar(); }
}

// ─── Line Numbers ───────────────────────────────────────────────────────────
void UpdateLineNumbers() {
    if (g_hLineNum) InvalidateRect(g_hLineNum, nullptr, TRUE);
}

int GetLC() { return (int)SendMessageW(g_hEditor, EM_GETLINECOUNT, 0, 0); }

LRESULT CALLBACK LineNumProc(HWND hWnd, UINT msg, WPARAM w, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        RECT rc; GetClientRect(hWnd, &rc);

        // Border right edge
        HPEN hPen = CreatePen(PS_SOLID, 1, LINENUM_BORDER);
        HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
        MoveToEx(hdc, rc.right - 1, 0, nullptr); LineTo(hdc, rc.right - 1, rc.bottom);
        SelectObject(hdc, hOldPen); DeleteObject(hPen);

        int firstLine = (int)SendMessageW(g_hEditor, EM_GETFIRSTVISIBLELINE, 0, 0);
        int lineCount = GetLC();

        // Get line height
        int charIdx = (int)SendMessageW(g_hEditor, EM_LINEINDEX, firstLine, 0);
        POINT pt = { 0, 0 };
        SendMessageW(g_hEditor, EM_POSFROMCHAR, (WPARAM)&pt, charIdx);

        int charIdx2 = (int)SendMessageW(g_hEditor, EM_LINEINDEX, firstLine + 1, 0);
        POINT pt2 = { 0, 0 };
        if (charIdx2 >= 0)
            SendMessageW(g_hEditor, EM_POSFROMCHAR, (WPARAM)&pt2, charIdx2);
        else
            pt2.y = pt.y + 18;

        int lineH = max(1, pt2.y - pt.y);
        int visLines = (rc.bottom - rc.top) / lineH + 2;

        SelectObject(hdc, g_hFont);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, LINENUM_TEXT);

        wchar_t buf[32];
        for (int i = firstLine; i < firstLine + visLines && i < lineCount; i++) {
            POINT p = { 0, 0 };
            int ci = (int)SendMessageW(g_hEditor, EM_LINEINDEX, i, 0);
            if (ci < 0) break;
            SendMessageW(g_hEditor, EM_POSFROMCHAR, (WPARAM)&p, ci);
            RECT lr = { 4, p.y, rc.right - 6, p.y + lineH };
            swprintf(buf, 32, L"%d", i + 1);
            DrawTextW(hdc, buf, -1, &lr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(hWnd, msg, w, lp);
}

LRESULT CALLBACK EditorSubclass(HWND h, UINT msg, WPARAM w, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_VSCROLL || msg == WM_MOUSEWHEEL || msg == WM_SIZE) UpdateLineNumbers();
    return DefSubclassProc(h, msg, w, lp);
}

// ─── Highlighting ───────────────────────────────────────────────────────────
void DoHighlight() {
    if (g_isHighlighting) return;
    g_isHighlighting = true;

    int len = GetWindowTextLengthW(g_hEditor);
    if (len <= 0 || len > 500000) { g_isHighlighting = false; return; }

    std::wstring txt(len + 1, L'\0');
    GetWindowTextW(g_hEditor, &txt[0], len + 1);
    txt.resize(len);

    // Process visible range
    int vl = (int)SendMessageW(g_hEditor, EM_GETFIRSTVISIBLELINE, 0, 0);
    int li = (int)SendMessageW(g_hEditor, EM_LINEINDEX, vl, 0);
    int start = max(0, li - 50);
    int end = min(len, li + 3000);
    int hlLen = end - start;
    if (hlLen <= 0) { g_isHighlighting = false; return; }

    // Reset formatting for visible range
    CHARRANGE cr;
    SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);

    auto applyFmt = [&](int s, int e, COLORREF col, bool bold = false, bool italic = false) {
        if (s >= e || s >= hlLen) return;
        if (e > hlLen) e = hlLen;
        CHARRANGE sel = { start + s, start + e };
        SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&sel);
        CHARFORMAT2W cf = {};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR | CFM_BOLD | CFM_ITALIC;
        cf.crTextColor = col;
        cf.dwEffects = (bold ? CFE_BOLD : 0) | (italic ? CFE_ITALIC : 0);
        SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    };

    // Reset selection to default first
    CHARRANGE resetSel = { start, start + hlLen };
    SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&resetSel);
    CHARFORMAT2W cfDef = {};
    cfDef.cbSize = sizeof(cfDef);
    cfDef.dwMask = CFM_COLOR | CFM_BOLD | CFM_ITALIC;
    cfDef.crTextColor = COL_DEFAULT;
    cfDef.dwEffects = 0;
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfDef);

    // State machine
    enum St { ST_DEF, ST_LCMT, ST_BCMT, ST_STR, ST_CHR, ST_PRE };
    St st = ST_DEF;
    int ts = 0;
    wchar_t sc = L'"';
    // Track whether we need to re-scan from start of line for preprocessor
    // Simple approach: single-pass state machine

    for (int i = 0; i < hlLen; i++) {
        wchar_t c = txt[start + i];
        wchar_t n = (i + 1 < hlLen) ? txt[start + i + 1] : 0;

        switch (st) {
        case ST_DEF:
            if (c == L'/' && n == L'/') { st = ST_LCMT; ts = i; i++; }
            else if (c == L'/' && n == L'*') { st = ST_BCMT; ts = i; i++; }
            else if (c == L'"') { st = ST_STR; sc = L'"'; ts = i; }
            else if (c == L'\'') { st = ST_CHR; sc = L'\''; ts = i; }
            else if (c == L'#' && (i == 0 || txt[start + i - 1] == L'\n')) { st = ST_PRE; ts = i; }
            else if (iswdigit(c) || (c == L'.' && n && iswdigit(n))) {
                int ns = i;
                if (c == L'0' && (n == L'x' || n == L'X')) {
                    i += 2; while (i < hlLen && iswxdigit(txt[start + i])) i++;
                } else {
                    i++; while (i < hlLen && (iswdigit(txt[start + i]) || txt[start + i] == L'.'))
                        i++;
                }
                if (i < hlLen && (txt[start + i] == L'f' || txt[start + i] == L'F' || txt[start + i] == L'l' || txt[start + i] == L'L'))
                    i++;
                applyFmt(ns, i, COL_NUMBER);
                i--;
            } else if (iswalpha(c) || c == L'_') {
                int ks = i;
                while (i < hlLen && (iswalnum(txt[start + i]) || txt[start + i] == L'_')) i++;
                std::string kw;
                for (int k = ks; k < i; k++) if (txt[start + k] < 128) kw += (char)txt[start + k];
                if (keywords.count(kw)) applyFmt(ks, i, COL_KEYWORD, true);
                i--;
            }
            break;
        case ST_LCMT:
            if (c == L'\n') { applyFmt(ts, i, COL_COMMENT, false, true); st = ST_DEF; }
            break;
        case ST_BCMT:
            if (c == L'*' && n == L'/') { i++; applyFmt(ts, i + 1, COL_COMMENT, false, true); st = ST_DEF; }
            break;
        case ST_STR: case ST_CHR:
            if (c == L'\\') i++;
            else if (c == sc) { applyFmt(ts, i + 1, COL_STRING); st = ST_DEF; }
            else if (c == L'\n') { applyFmt(ts, i, COL_STRING); st = ST_DEF; }
            break;
        case ST_PRE:
            if (c == L'\n') { applyFmt(ts, i, COL_PREPROC); st = ST_DEF; }
            break;
        }
        if (st == ST_BCMT && i >= hlLen - 1) applyFmt(ts, hlLen, COL_COMMENT, false, true);
        if (st == ST_LCMT && i >= hlLen - 1) applyFmt(ts, hlLen, COL_COMMENT, false, true);
        if (st == ST_PRE && i >= hlLen - 1) applyFmt(ts, hlLen, COL_PREPROC);
        if ((st == ST_STR || st == ST_CHR) && i >= hlLen - 1) applyFmt(ts, hlLen, COL_STRING);
    }

    SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&cr);
    g_isHighlighting = false;
}

// ─── File I/O ───────────────────────────────────────────────────────────────
bool OpenFile(const wchar_t* path) {
    HANDLE hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return false;

    DWORD sz = GetFileSize(hf, nullptr);
    std::wstring text;
    if (sz > 0) {
        char bom[3] = {}; DWORD rd = 0;
        ReadFile(hf, bom, 3, &rd, nullptr);
        UINT cp = CP_UTF8; int skip = 0;
        if (rd >= 3 && (BYTE)bom[0] == 0xEF && (BYTE)bom[1] == 0xBB && (BYTE)bom[2] == 0xBF) skip = 3;

        SetFilePointer(hf, skip, nullptr, FILE_BEGIN);
        DWORD rem = sz - skip;
        std::string utf8(rem + 1, '\0');
        ReadFile(hf, &utf8[0], rem, &rd, nullptr);
        utf8.resize(rd);
        int need = MultiByteToWideChar(cp, 0, utf8.c_str(), -1, nullptr, 0);
        text.resize(need);
        MultiByteToWideChar(cp, 0, utf8.c_str(), -1, &text[0], need);
        if (need > 0) text.resize(need - 1);
    }
    CloseHandle(hf);

    g_suppressChange = true;
    SetWindowTextW(g_hEditor, text.c_str());
    g_suppressChange = false;
    g_filePath = path; g_modified = false;
    UpdateTitle();
    DoHighlight();
    UpdateStatusBar();
    return true;
}

bool SaveFile(const wchar_t* path) {
    int len = GetWindowTextLengthW(g_hEditor);
    std::wstring text(len + 1, L'\0');
    GetWindowTextW(g_hEditor, &text[0], len + 1);
    text.resize(len);

    HANDLE hf = CreateFileW(path, GENERIC_WRITE, 0, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return false;

    BYTE bom[] = { 0xEF, 0xBB, 0xBF };
    DWORD wr = 0;
    WriteFile(hf, bom, 3, &wr, nullptr);
    int u8len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string u8(u8len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &u8[0], u8len, nullptr, nullptr);
    if (u8len > 0) u8.resize(u8len - 1);
    WriteFile(hf, u8.c_str(), (DWORD)u8.size(), &wr, nullptr);
    CloseHandle(hf);
    g_filePath = path; g_modified = false;
    UpdateTitle();
    return true;
}

bool SaveFile() {
    if (g_filePath.empty()) {
        wchar_t p[MAX_PATH] = {};
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_hWnd;
        ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0C/C++ (*.cpp;*.c;*.h)\0*.cpp;*.c;*.h\0文本 (*.txt)\0*.txt\0";
        ofn.lpstrFile = p; ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"cpp";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
        if (!GetSaveFileNameW(&ofn)) return false;
        g_filePath = p;
    }
    return SaveFile(g_filePath.c_str());
}

// ─── Find Dialog ────────────────────────────────────────────────────────────
INT_PTR CALLBACK FindDlgProc(HWND hDlg, UINT msg, WPARAM w, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetFocus(GetDlgItem(hDlg, IDC_FIND_EDIT));
        return FALSE;
    }
    if (msg == WM_COMMAND) {
        if (LOWORD(w) == IDOK) {
            wchar_t buf[256] = {};
            GetDlgItemTextW(hDlg, IDC_FIND_EDIT, buf, 256);
            if (buf[0]) {
                FINDTEXTEXW ft = {};
                CHARRANGE cr;
                SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);
                ft.chrg.cpMin = cr.cpMax; ft.chrg.cpMax = -1;
                ft.lpstrText = buf;
                LRESULT pos = SendMessageW(g_hEditor, EM_FINDTEXTEXW, FR_DOWN, (LPARAM)&ft);
                if (pos == -1) {
                    ft.chrg.cpMin = 0; ft.chrg.cpMax = cr.cpMax;
                    pos = SendMessageW(g_hEditor, EM_FINDTEXTEXW, FR_DOWN, (LPARAM)&ft);
                }
                if (pos != -1) {
                    CHARRANGE sel = { ft.chrgText.cpMin, ft.chrgText.cpMax };
                    SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&sel);
                    SendMessageW(g_hEditor, EM_SCROLLCARET, 0, 0);
                } else MessageBeep(MB_ICONASTERISK);
            }
        } else {
            EndDialog(hDlg, LOWORD(w));
            SetFocus(g_hEditor);
            return TRUE;
        }
    }
    return 0;
}

void DoFind() {
    DialogBoxW(g_hInst, MAKEINTRESOURCEW(IDD_FIND), g_hWnd, FindDlgProc);
}

// ─── GoTo Dialog ────────────────────────────────────────────────────────────
INT_PTR CALLBACK GotoDlgProc(HWND hDlg, UINT msg, WPARAM w, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetFocus(GetDlgItem(hDlg, IDC_GOTO_EDIT));
        return FALSE;
    }
    if (msg == WM_COMMAND) {
        if (LOWORD(w) == IDOK) {
            wchar_t buf[32] = {};
            GetDlgItemTextW(hDlg, IDC_GOTO_EDIT, buf, 32);
            int line = _wtoi(buf);
            if (line > 0) {
                int ci = (int)SendMessageW(g_hEditor, EM_LINEINDEX, line - 1, 0);
                if (ci >= 0) {
                    CHARRANGE sel = { ci, ci };
                    SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&sel);
                    SendMessageW(g_hEditor, EM_SCROLLCARET, 0, 0);
                } else MessageBeep(MB_ICONASTERISK);
            }
        }
        EndDialog(hDlg, LOWORD(w));
        SetFocus(g_hEditor);
        return TRUE;
    }
    return 0;
}

void DoGoToLine() {
    DialogBoxW(g_hInst, MAKEINTRESOURCEW(IDD_GOTO), g_hWnd, GotoDlgProc);
}

// ─── UI ─────────────────────────────────────────────────────────────────────
void UpdateTitle() {
    std::wstring t = L"CodeEditor - ";
    t += g_filePath.empty() ? L"未命名" : g_filePath;
    if (g_modified) t += L" *";
    SetWindowTextW(g_hWnd, t.c_str());
}

void UpdateStatusBar() {
    CHARRANGE cr;
    SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);
    int line = (int)SendMessageW(g_hEditor, EM_LINEFROMCHAR, cr.cpMin, 0);
    int ls = (int)SendMessageW(g_hEditor, EM_LINEINDEX, line, 0);
    int col = cr.cpMin - ls + 1;
    int lc = GetLC();
    wchar_t buf[256];
    swprintf(buf, 256, L"  行 %d, 列 %d  |  共 %d 行  |  缩放: %dpt  |  %s",
        line + 1, col, lc, GetFS(), g_wrap ? L"自动换行" : L"无换行");
    SetWindowTextW(GetDlgItem(g_hWnd, IDC_STATUSBAR), buf);
}

// ─── WndProc ────────────────────────────────────────────────────────────────
void OnSize(HWND h) {
    RECT rc; GetClientRect(h, &rc);
    int sh = 24;
    HWND hs = GetDlgItem(h, IDC_STATUSBAR);
    if (hs) MoveWindow(hs, 0, rc.bottom - sh, rc.right, sh, TRUE);
    if (g_hLineNum) MoveWindow(g_hLineNum, 0, 0, LINENUM_WIDTH, rc.bottom - sh, TRUE);
    if (g_hEditor) MoveWindow(g_hEditor, LINENUM_WIDTH, 0, rc.right - LINENUM_WIDTH, rc.bottom - sh, TRUE);
}

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM w, LPARAM lp) {
    switch (msg) {
    case WM_SIZE: OnSize(h); break;
    case WM_SETFOCUS: if (g_hEditor) SetFocus(g_hEditor); break;

    case WM_COMMAND: {
        int id = LOWORD(w);
        switch (id) {
        case IDM_NEW: {
            if (g_modified) {
                int r = MessageBoxW(h, L"文件已修改，是否保存？", L"CodeEditor",
                    MB_YESNOCANCEL | MB_ICONQUESTION);
                if (r == IDCANCEL) break; if (r == IDYES && !SaveFile()) break;
            }
            g_filePath.clear(); g_modified = false;
            g_suppressChange = true; SetWindowTextW(g_hEditor, L""); g_suppressChange = false;
            UpdateTitle(); UpdateStatusBar();
            break;
        }
        case IDM_OPEN: {
            if (g_modified) {
                int r = MessageBoxW(h, L"文件已修改，是否保存？", L"CodeEditor",
                    MB_YESNOCANCEL | MB_ICONQUESTION);
                if (r == IDCANCEL) break; if (r == IDYES && !SaveFile()) break;
            }
            wchar_t p[MAX_PATH] = {};
            OPENFILENAMEW ofn = {};
            ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = h;
            ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0C/C++ (*.cpp;*.c;*.h)\0*.cpp;*.c;*.h\0文本 (*.txt)\0*.txt\0";
            ofn.lpstrFile = p; ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
            if (GetOpenFileNameW(&ofn)) OpenFile(p);
            break;
        }
        case IDM_SAVE: SaveFile(); break;
        case IDM_SAVEAS: {
            wchar_t p[MAX_PATH] = {};
            OPENFILENAMEW ofn = {};
            ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = h;
            ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0C/C++ (*.cpp;*.c;*.h)\0*.cpp;*.c;*.h\0";
            ofn.lpstrFile = p; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = L"cpp";
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
            if (GetSaveFileNameW(&ofn)) SaveFile(p);
            break;
        }
        case IDM_EXIT: SendMessageW(h, WM_CLOSE, 0, 0); break;
        case IDM_UNDO: SendMessageW(g_hEditor, EM_UNDO, 0, 0); break;
        case IDM_REDO: SendMessageW(g_hEditor, EM_REDO, 0, 0); break;
        case IDM_CUT: SendMessageW(g_hEditor, WM_CUT, 0, 0); break;
        case IDM_COPY: SendMessageW(g_hEditor, WM_COPY, 0, 0); break;
        case IDM_PASTE: SendMessageW(g_hEditor, WM_PASTE, 0, 0); break;
        case IDM_SELALL: SendMessageW(g_hEditor, EM_SETSEL, 0, -1); break;
        case IDM_FIND: DoFind(); break;
        case IDM_GOTOLINE: DoGoToLine(); break;
        case IDM_WRAP:
            g_wrap = !g_wrap;
            SendMessageW(g_hEditor, EM_SETTEXTMODE, g_wrap ? TM_RICHTEXT : TM_PLAINTEXT, 0);
            CheckMenuItem(GetMenu(h), IDM_WRAP, MF_BYCOMMAND | (g_wrap ? MF_CHECKED : MF_UNCHECKED));
            break;
        case IDM_ZOOMIN: ZoomText(1); break;
        case IDM_ZOOMOUT: ZoomText(-1); break;
        }
        return 0;
    }

    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)lp;
        if (nm->hwndFrom == g_hEditor) {
            if (nm->code == EN_CHANGE && !g_suppressChange) {
                g_modified = true; UpdateTitle();
                KillTimer(h, HIGHLIGHT_TIMER); SetTimer(h, HIGHLIGHT_TIMER, 500, nullptr);
            }
            if (nm->code == EN_SELCHANGE) UpdateStatusBar();
            if (nm->code == EN_SCROLL) UpdateLineNumbers();
        }
        return 0;
    }

    case WM_TIMER:
        if (w == HIGHLIGHT_TIMER) { KillTimer(h, HIGHLIGHT_TIMER); DoHighlight(); }
        break;

    case WM_CLOSE: {
        if (g_modified) {
            int r = MessageBoxW(h, L"文件已修改，是否保存？", L"CodeEditor",
                MB_YESNOCANCEL | MB_ICONQUESTION);
            if (r == IDCANCEL) return 0; if (r == IDYES && !SaveFile()) return 0;
        }
        DestroyWindow(h);
        return 0;
    }

    case WM_DESTROY:
        if (g_hFont) DeleteObject(g_hFont);
        RemoveWindowSubclass(g_hEditor, EditorSubclass, 0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, lp);
}
