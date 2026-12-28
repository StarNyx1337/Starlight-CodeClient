#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <string>
#include <vector>
#include <cmath>

namespace slui {

inline int Scale(int v, int dpi) { return MulDiv(v, dpi, 96); }

inline int GetSystemDpi() {
    HDC dc = GetDC(nullptr);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    return dpi > 0 ? dpi : 96;
}

inline HFONT MakeFont(int points, bool bold, int dpi) {
    return CreateFontW(-MulDiv(points, dpi, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                       FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

inline BYTE ClampByte(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<BYTE>(v);
}

inline COLORREF Lerp(COLORREF a, COLORREF b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    int r = static_cast<int>(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t);
    int g = static_cast<int>(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t);
    int bl = static_cast<int>(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
    return RGB(ClampByte(r), ClampByte(g), ClampByte(bl));
}

inline COLORREF CycleColor(float t) {
    t -= std::floor(t);
    const COLORREF p[4] = {
        RGB(167, 139, 250), RGB(96, 165, 250),
        RGB(52, 211, 153), RGB(167, 139, 250)
    };
    float s = t * 3.0f;
    int i = static_cast<int>(s);
    if (i < 0) i = 0;
    if (i > 2) i = 2;
    return Lerp(p[i], p[i + 1], s - static_cast<float>(i));
}

inline void FillGradient(HDC dc, const RECT& rc, COLORREF c1, COLORREF c2, bool vertical) {
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    TRIVERTEX v[2] = {};
    v[0].x = rc.left;
    v[0].y = rc.top;
    v[0].Red = static_cast<COLOR16>(GetRValue(c1) << 8);
    v[0].Green = static_cast<COLOR16>(GetGValue(c1) << 8);
    v[0].Blue = static_cast<COLOR16>(GetBValue(c1) << 8);
    v[0].Alpha = 0xFF00;
    v[1].x = rc.right;
    v[1].y = rc.bottom;
    v[1].Red = static_cast<COLOR16>(GetRValue(c2) << 8);
    v[1].Green = static_cast<COLOR16>(GetGValue(c2) << 8);
    v[1].Blue = static_cast<COLOR16>(GetBValue(c2) << 8);
    v[1].Alpha = 0xFF00;
    GRADIENT_RECT g = {0, 1};
    GradientFill(dc, v, 2, &g, 1, vertical ? GRADIENT_FILL_RECT_V : GRADIENT_FILL_RECT_H);
}

inline void DrawPanel(HDC dc, const RECT& rc, COLORREF fill, COLORREF border, int radius) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBr = SelectObject(dc, br);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBr);
    DeleteObject(pen);
    DeleteObject(br);
}

inline void DrawLabel(HDC dc, const std::wstring& text, const RECT& rc, HFONT font,
                      COLORREF color, UINT flags) {
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT r = rc;
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r, flags);
    SelectObject(dc, oldFont);
}

inline void DrawGradientText(HDC dc, const std::wstring& text, int x, int y, int width,
                             int height, HFONT font, int phase, int align, int dpi) {
    (void)height;
    (void)dpi;
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    std::vector<int> widths;
    widths.reserve(text.size());
    int total = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        SIZE sz = {};
        GetTextExtentPoint32W(dc, &text[i], 1, &sz);
        widths.push_back(sz.cx);
        total += sz.cx;
    }
    int startX = x;
    if (align == 1) startX = x + (width - total) / 2;
    else if (align == 2) startX = x + width - total;

    const int n = static_cast<int>(text.size());
    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(phase) / 255.0f;
        if (n > 1) t += static_cast<float>(i) / static_cast<float>(n - 1);
        SetTextColor(dc, CycleColor(t));
        TextOutW(dc, startX, y, &text[static_cast<size_t>(i)], 1);
        startX += widths[static_cast<size_t>(i)];
    }
    SelectObject(dc, oldFont);
}

inline void DrawStar(HDC dc, int cx, int cy, int outerR, int innerR, int points,
                     float angle, COLORREF color) {
    std::vector<POINT> pts(static_cast<size_t>(points) * 2);
    const float pi = 3.14159265358979323846f;
    for (int i = 0; i < points * 2; ++i) {
        float a = angle + static_cast<float>(i) * pi / static_cast<float>(points);
        int r = (i % 2 == 0) ? outerR : innerR;
        pts[static_cast<size_t>(i)].x = cx + static_cast<LONG>(std::cos(a) * r);
        pts[static_cast<size_t>(i)].y = cy + static_cast<LONG>(std::sin(a) * r);
    }
    HBRUSH br = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldBr = SelectObject(dc, br);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    Polygon(dc, pts.data(), points * 2);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBr);
    DeleteObject(pen);
    DeleteObject(br);
}

inline void DrawOwnerButton(const DRAWITEMSTRUCT* dis, HFONT font, bool primary,
                            COLORREF c1, COLORREF c2) {
    if (!dis) return;
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;

    COLORREF border = RGB(95, 105, 190);
    if (primary) {
        COLORREF a = c1;
        COLORREF b = c2;
        if (disabled) {
            a = RGB(75, 80, 110);
            b = RGB(60, 64, 92);
        } else if (pressed) {
            a = Lerp(c1, RGB(0, 0, 0), 0.25f);
            b = Lerp(c2, RGB(0, 0, 0), 0.25f);
        }
        FillGradient(dc, rc, a, b, false);
        border = disabled ? RGB(100, 105, 130) : Lerp(c2, RGB(255, 255, 255), 0.25f);
    } else {
        COLORREF fill = disabled ? RGB(40, 42, 64)
                                 : (pressed ? RGB(55, 60, 105) : RGB(34, 38, 78));
        HBRUSH br = CreateSolidBrush(fill);
        FillRect(dc, &rc, br);
        DeleteObject(br);
        border = disabled ? RGB(70, 74, 100) : RGB(95, 105, 190);
    }

    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBr = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(dc, oldBr);
    SelectObject(dc, oldPen);
    DeleteObject(pen);

    wchar_t text[128] = {};
    GetWindowTextW(dis->hwndItem, text, 128);
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? RGB(140, 145, 170) : RGB(245, 247, 255));
    RECT tr = rc;
    DrawTextW(dc, text, -1, &tr,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, oldFont);
}

struct SplashState {
    DWORD start;
    DWORD duration;
    int dpi;
    std::wstring subtitle;
};

inline void PaintSplash(HWND hwnd, HDC target, SplashState& st) {
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    const int w = rc.right;
    const int h = rc.bottom;
    if (w <= 0 || h <= 0) return;
    const int dpi = st.dpi;
    const DWORD elapsed = GetTickCount() - st.start;
    float progress = 1.0f;
    if (st.duration > 0) {
        progress = elapsed >= st.duration
                       ? 1.0f
                       : static_cast<float>(elapsed) / static_cast<float>(st.duration);
    }
    const int phase = static_cast<int>(elapsed * 0.14f) % 256;

    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    FillGradient(mem, rc, RGB(9, 8, 30), RGB(38, 20, 82), true);

    const int cx = w / 2;
    const int cy = Scale(92, dpi);
    DrawStar(mem, cx, cy, Scale(44, dpi), Scale(19, dpi), 5,
             elapsed * 0.0022f, CycleColor(static_cast<float>(phase) / 255.0f));

    const int ringR = Scale(58, dpi);
    HPEN ringPen = CreatePen(PS_SOLID, Scale(2, dpi),
                             CycleColor(1.0f - static_cast<float>(phase) / 255.0f));
    HGDIOBJ oldPen = SelectObject(mem, ringPen);
    HGDIOBJ oldBr = SelectObject(mem, GetStockObject(NULL_BRUSH));
    Ellipse(mem, cx - ringR, cy - ringR, cx + ringR, cy + ringR);
    SelectObject(mem, oldBr);
    SelectObject(mem, oldPen);
    DeleteObject(ringPen);

    DrawStar(mem, Scale(80, dpi), Scale(70, dpi), Scale(10, dpi), Scale(4, dpi), 5,
             -elapsed * 0.0015f,
             CycleColor(static_cast<float>(phase) / 255.0f + 0.30f));
    DrawStar(mem, w - Scale(86, dpi), Scale(104, dpi), Scale(8, dpi), Scale(3, dpi), 5,
             elapsed * 0.0018f,
             CycleColor(static_cast<float>(phase) / 255.0f + 0.60f));

    HFONT titleFont = MakeFont(27, true, dpi);
    DrawGradientText(mem, L"Starlight CodeClient", 0, Scale(158, dpi), w, Scale(56, dpi),
                     titleFont, phase, 1, dpi);
    DeleteObject(titleFont);

    HFONT subFont = MakeFont(11, false, dpi);
    const int dots = static_cast<int>((elapsed / 320) % 4);
    std::wstring sub = st.subtitle + std::wstring(static_cast<size_t>(dots), L'.');
    RECT sr = {0, Scale(226, dpi), w, Scale(252, dpi)};
    DrawLabel(mem, sub, sr, subFont, RGB(185, 200, 255),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(subFont);

    RECT track = {Scale(105, dpi), Scale(276, dpi), w - Scale(105, dpi), Scale(286, dpi)};
    DrawPanel(mem, track, RGB(20, 20, 52), RGB(90, 95, 180), Scale(10, dpi));
    const int innerL = track.left + 2;
    const int innerR = track.right - 2;
    const int innerT = track.top + 2;
    const int innerB = track.bottom - 2;
    const int fillW = static_cast<int>((innerR - innerL) * progress);
    if (fillW > 0) {
        int saved = SaveDC(mem);
        IntersectClipRect(mem, innerL, innerT, innerL + fillW, innerB);
        RECT full = {innerL, innerT, innerR, innerB};
        FillGradient(mem, full, RGB(167, 139, 250), RGB(52, 211, 153), false);
        RestoreDC(mem, saved);
    }

    BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

inline LRESULT CALLBACK SplashProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SplashState* st = reinterpret_cast<SplashState*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = static_cast<SplashState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            SetTimer(hwnd, 1, 30, nullptr);
            return 0;
        }
        case WM_TIMER: {
            if (!st) break;
            const DWORD elapsed = GetTickCount() - st->start;
            if (elapsed >= st->duration) {
                DestroyWindow(hwnd);
                return 0;
            }
            int alpha = 255;
            if (elapsed < 260) {
                alpha = static_cast<int>(255 * elapsed / 260);
            } else if (elapsed + 300 > st->duration) {
                const DWORD left = st->duration - elapsed;
                alpha = static_cast<int>(255 * left / 300);
            }
            if (alpha < 0) alpha = 0;
            if (alpha > 255) alpha = 255;
            if (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_LAYERED) {
                SetLayeredWindowAttributes(hwnd, 0, static_cast<BYTE>(alpha), LWA_ALPHA);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            if (st) PaintSplash(hwnd, dc, *st);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

inline void ShowSplash(HINSTANCE hinst, const wchar_t* subtitle, int dpi,
                       DWORD durationMs) {
    const wchar_t* cls = L"StarlightUiSplashWnd";
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SplashProc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = cls;

    WNDCLASSEXW existing = {};
    if (!GetClassInfoExW(hinst, cls, &existing)) {
        if (!RegisterClassExW(&wc)) return;
    }

    SplashState st = {};
    st.start = GetTickCount();
    st.duration = durationMs;
    st.dpi = dpi;
    st.subtitle = subtitle ? subtitle : L"";

    const int w = Scale(600, dpi);
    const int h = Scale(330, dpi);
    const int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW, cls,
                                L"Starlight CodeClient", WS_POPUP, x, y, w, h,
                                nullptr, nullptr, hinst, &st);
    if (!hwnd) return;

    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, Scale(24, dpi), Scale(24, dpi));
    if (rgn) {
        if (!SetWindowRgn(hwnd, rgn, TRUE)) DeleteObject(rgn);
    }
    SetLayeredWindowAttributes(hwnd, 0, 0, LWA_ALPHA);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

}  // namespace slui
