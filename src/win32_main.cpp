// Windows front end: window, GDI+ painter, input, file dialogs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <map>
#include <vector>
#include <cmath>

#include "app.h"
#include "render.h"

using namespace ls;
using Gdiplus::DashCapRound;
using Gdiplus::Font;
using Gdiplus::FontFamily;
using Gdiplus::FontStyleBold;
using Gdiplus::FontStyleRegular;
using Gdiplus::GdiplusShutdown;
using Gdiplus::GdiplusStartup;
using Gdiplus::GdiplusStartupInput;
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::GraphicsState;
using Gdiplus::LineCapRound;
using Gdiplus::LineJoinRound;
using Gdiplus::Pen;
using Gdiplus::PixelOffsetModeHalf;
using Gdiplus::PointF;
using Gdiplus::REAL;
using Gdiplus::RectF;
using Gdiplus::SmoothingModeAntiAlias;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringAlignmentFar;
using Gdiplus::StringAlignmentNear;
using Gdiplus::StringFormat;
using Gdiplus::StringFormatFlagsMeasureTrailingSpaces;
using Gdiplus::StringFormatFlagsNoClip;
using Gdiplus::StringFormatFlagsNoWrap;
using Gdiplus::StringTrimmingNone;
using Gdiplus::TextRenderingHintClearTypeGridFit;
using Gdiplus::UnitPixel;

#ifndef GET_X_LPARAM_SAFE
#define GET_X_LPARAM_SAFE(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM_SAFE(lp) ((int)(short)HIWORD(lp))
#endif

// ------------------------------------------------------------------ helpers
static std::wstring widen(const std::string &s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string narrow(const std::wstring &w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static Gdiplus::Color toGp(const Color &c) { return Gdiplus::Color(c.a, c.r, c.g, c.b); }

// ------------------------------------------------------------------ painter
class GdiPainter : public Draw {
public:
    Graphics *g = nullptr;
    float scale = 1.f;
    std::map<int, Font *> fonts;
    std::vector<GraphicsState> clipStack;

    ~GdiPainter() override {
        for (auto &kv : fonts) delete kv.second;
    }

    Font *fontFor(float size, bool bold, bool mono) {
        int px = (int)std::lround(size * scale * 4.f);
        if (px < 20) px = 20;
        int key = px | (bold ? (1 << 20) : 0) | (mono ? (1 << 21) : 0);
        auto it = fonts.find(key);
        if (it != fonts.end()) return it->second;
        const WCHAR *fam = mono ? L"Consolas" : L"Segoe UI";
        FontFamily family(fam);
        Font *f = nullptr;
        if (family.IsAvailable()) {
            f = new Font(&family, px / 4.0f, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        } else {
            f = new Font(L"Tahoma", px / 4.0f, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        }
        fonts[key] = f;
        return f;
    }

    static void setupFormat(StringFormat &sf, Align a) {
        sf.SetTrimming(StringTrimmingNone);
        sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip | StringFormatFlagsMeasureTrailingSpaces);
        if (a == Align::Left) sf.SetAlignment(StringAlignmentNear);
        else if (a == Align::Center) sf.SetAlignment(StringAlignmentCenter);
        else sf.SetAlignment(StringAlignmentFar);
        sf.SetLineAlignment(StringAlignmentNear);
    }

    void fillRect(Recti r, Color cc, float radius) override {
        if (r.w <= 0 || r.h <= 0) return;
        SolidBrush br(toGp(cc));
        RectF rf{(REAL)(r.x * scale), (REAL)(r.y * scale), (REAL)(r.w * scale), (REAL)(r.h * scale)};
        if (radius <= 0.5f) {
            g->FillRectangle(&br, rf);
        } else {
            float rad = std::min(radius * scale, std::min(rf.Width, rf.Height) / 2.f);
            GraphicsPath p;
            addRound(p, rf, rad);
            g->FillPath(&br, &p);
        }
    }
    void strokeRect(Recti r, Color cc, float width, float radius) override {
        if (r.w <= 0 || r.h <= 0) return;
        Pen pen(toGp(cc), std::max(0.6f, width * scale));
        RectF rf{(REAL)(r.x * scale) + 0.5f, (REAL)(r.y * scale) + 0.5f, (REAL)(r.w * scale) - 1.f,
                 (REAL)(r.h * scale) - 1.f};
        if (radius <= 0.5f) {
            g->DrawRectangle(&pen, rf);
        } else {
            float rad = std::min(radius * scale, std::min(rf.Width, rf.Height) / 2.f);
            GraphicsPath p;
            addRound(p, rf, rad);
            g->DrawPath(&pen, &p);
        }
    }
    static void addRound(GraphicsPath &p, RectF rf, float rad) {
        if (rad < 0.5f) { p.AddRectangle(rf); return; }
        REAL d = rad * 2;
        p.AddArc(rf.X, rf.Y, d, d, 180, 90);
        p.AddArc(rf.X + rf.Width - d, rf.Y, d, d, 270, 90);
        p.AddArc(rf.X + rf.Width - d, rf.Y + rf.Height - d, d, d, 0, 90);
        p.AddArc(rf.X, rf.Y + rf.Height - d, d, d, 90, 90);
        p.CloseFigure();
    }
    void line(Vec2i a, Vec2i b, Color cc, float width) override {
        Pen pen(toGp(cc), std::max(0.7f, width * scale));
        pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g->DrawLine(&pen, (REAL)(a.x * scale), (REAL)(a.y * scale), (REAL)(b.x * scale), (REAL)(b.y * scale));
    }
    void polyline(const std::vector<Vec2i> &pts, Color cc, float width) override {
        if (pts.size() < 2) return;
        Pen pen(toGp(cc), std::max(0.7f, width * scale));
        pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        pen.SetLineJoin(LineJoinRound);
        std::vector<PointF> fp;
        fp.reserve(pts.size());
        for (auto &p : pts) fp.push_back(PointF((REAL)(p.x * scale), (REAL)(p.y * scale)));
        g->DrawLines(&pen, fp.data(), (INT)fp.size());
    }
    void circle(Vec2i c, float rad, Color fill, Color stroke, float strokeW) override {
        REAL rr = rad * scale;
        REAL x = c.x * scale - rr, y = c.y * scale - rr;
        if (fill.a > 0) {
            SolidBrush br(toGp(fill));
            g->FillEllipse(&br, x, y, rr * 2, rr * 2);
        }
        if (stroke.a > 0 && strokeW > 0) {
            Pen pen(toGp(stroke), std::max(0.7f, strokeW * scale));
            g->DrawEllipse(&pen, x, y, rr * 2, rr * 2);
        }
    }
    void text(const std::string &utf8, Vec2i pos, Color cc, float size, Align align, bool bold, bool mono) override {
        if (utf8.empty()) return;
        std::wstring w = widen(utf8);
        Font *f = fontFor(size, bold, mono);
        SolidBrush br(toGp(cc));
        StringFormat sf;
        setupFormat(sf, align);
        RectF layout;
        REAL h = (REAL)(size * scale * 1.4f);
        REAL x = (REAL)(pos.x * scale);
        REAL y = (REAL)(pos.y * scale) - h / 2.f;
        layout = RectF(x - 2000.f, y, 4000.f, h);
        if (align == Align::Left) layout = RectF(x, y, 4000.f, h);
        else if (align == Align::Right) layout = RectF(x - 4000.f, y, 4000.f, h);
        g->DrawString(w.c_str(), (INT)w.size(), f, layout, &sf, &br);
    }
    Vec2i textSize(const std::string &utf8, float size, bool bold, bool mono) override {
        if (utf8.empty()) return {0, (int)(size * 1.4f)};
        std::wstring w = widen(utf8);
        Font *f = fontFor(size, bold, mono);
        StringFormat sf;
        setupFormat(sf, Align::Left);
        RectF layout(0, 0, 4000.f, (REAL)(size * scale * 2.f));
        RectF out;
        g->MeasureString(w.c_str(), (INT)w.size(), f, layout, &sf, &out);
        return {(int)std::ceil(out.Width / scale), (int)std::ceil(out.Height / scale)};
    }
    void pushClip(Recti r) override {
        clipStack.push_back(g->Save());
        g->SetClip(RectF((REAL)(r.x * scale), (REAL)(r.y * scale), (REAL)(r.w * scale), (REAL)(r.h * scale)));
    }
    void popClip() override {
        if (clipStack.empty()) return;
        g->Restore(clipStack.back());
        clipStack.pop_back();
    }
};

// ------------------------------------------------------------------ platform
static HWND g_hwnd = nullptr;

class WinPlatform : public Platform {
public:
    bool openFile(std::string &path) override {
        wchar_t buf[MAX_PATH] = L"";
        OPENFILENAMEW ofn;
        ZeroMemory(&ofn, sizeof ofn);
        ofn.lStructSize = sizeof ofn;
        ofn.hwndOwner = g_hwnd;
        ofn.lpstrFilter = L"Схемы Logic Sandbox (*.lcs)\0*.lcs\0Все файлы (*.*)\0*.*\0";
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
        ofn.lpstrDefExt = L"lcs";
        if (!GetOpenFileNameW(&ofn)) return false;
        path = narrow(buf);
        return true;
    }
    bool saveFile(std::string &path, const std::string &suggested) override {
        wchar_t buf[MAX_PATH] = L"";
        std::wstring sug = widen(suggested);
        if (sug.empty()) sug = L"Схема";
        for (auto &ch : sug)
            if (ch == L'/' || ch == L'\\' || ch == L':' || ch == L'*' || ch == L'?' || ch == L'"' || ch == L'<' ||
                ch == L'>' || ch == L'|')
                ch = L'_';
        wcsncpy(buf, sug.c_str(), MAX_PATH - 8);
        wcscat(buf, L".lcs");
        OPENFILENAMEW ofn;
        ZeroMemory(&ofn, sizeof ofn);
        ofn.lStructSize = sizeof ofn;
        ofn.hwndOwner = g_hwnd;
        ofn.lpstrFilter = L"Схемы Logic Sandbox (*.lcs)\0*.lcs\0Все файлы (*.*)\0*.*\0";
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
        ofn.lpstrDefExt = L"lcs";
        if (!GetSaveFileNameW(&ofn)) return false;
        path = narrow(buf);
        return true;
    }
    void message(const std::string &title, const std::string &text) override {
        MessageBoxW(g_hwnd, widen(text).c_str(), widen(title).c_str(), MB_OK | MB_ICONINFORMATION);
    }
    std::string appDataDir() override {
        wchar_t buf[MAX_PATH] = L"";
        DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
        std::wstring dir;
        if (n > 0 && n < MAX_PATH) dir = buf;
        else dir = L".";
        dir += L"\\LogicSandbox";
        CreateDirectoryW(dir.c_str(), nullptr);
        return narrow(dir);
    }
    void setCursor(int kind) override {
        LPCSTR name = IDC_ARROW;
        if (kind == 1) name = IDC_HAND;
        else if (kind == 2) name = IDC_CROSS;
        else if (kind == 3) name = IDC_SIZEALL;
        else if (kind == 4) name = IDC_IBEAM;
        SetCursor(LoadCursorA(nullptr, name));
    }
};

// ------------------------------------------------------------------ app glue
static App g_app;
static WinPlatform g_platform;
static GdiPainter g_painter;
static float g_scale = 1.f;
static HBITMAP g_back = nullptr;
static HDC g_backDC = nullptr;
static int g_bw = 0, g_bh = 0;
static ULONGLONG g_lastTick = 0;
static bool g_highSurrogate = false;
static wchar_t g_surrogate = 0;

static void ensureBackbuffer(int w, int h) {
    if (w == g_bw && h == g_bh && g_back) return;
    if (g_backDC) {
        DeleteDC(g_backDC);
        g_backDC = nullptr;
    }
    if (g_back) {
        DeleteObject(g_back);
        g_back = nullptr;
    }
    // 32-bit top-down DIB with a sane alpha channel: GDI+ alpha blending
    // needs it, a plain compatible bitmap has no usable alpha.
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    HDC screen = GetDC(g_hwnd);
    g_back = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    g_backDC = CreateCompatibleDC(screen);
    if (g_back) SelectObject(g_backDC, g_back);
    ReleaseDC(g_hwnd, screen);
    if (bits) memset(bits, 0xFF, (size_t)w * (size_t)h * 4);
    g_bw = w;
    g_bh = h;
}

static void repaint() {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(g_hwnd, &ps);
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) {
        EndPaint(g_hwnd, &ps);
        return;
    }
    ensureBackbuffer(w, h);
    {
        Graphics g(g_backDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g_painter.g = &g;
        g_painter.scale = g_scale;
        SolidBrush bgBrush(Gdiplus::Color(255, 16, 19, 24));
        g.FillRectangle(&bgBrush, 0, 0, w, h);
        g_app.draw(g_painter);
        g_painter.g = nullptr;
    }
    BitBlt(dc, 0, 0, w, h, g_backDC, 0, 0, SRCCOPY);
    EndPaint(g_hwnd, &ps);
}

static Mods currentMods() {
    Mods m;
    m.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    m.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    m.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    return m;
}

static void updateTitle() {
    static std::wstring last;
    std::wstring t = widen(g_app.circ.name);
    if (g_app.dirty) t += L" *";
    t += L" — Logic Sandbox";
    if (t != last) {
        SetWindowTextW(g_hwnd, t.c_str());
        last = t;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwnd = hwnd;
            return 0;
        case WM_SIZE: {
            int w = LOWORD(lp), h = HIWORD(lp);
            g_app.resize((int)std::lround(w / g_scale), (int)std::lround(h / g_scale));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_PAINT:
            repaint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_TIMER: {
            ULONGLONG now = GetTickCount64();
            double dt = (now - g_lastTick) / 1000.0;
            g_lastTick = now;
            if (dt < 0) dt = 0;
            if (dt > 0.25) dt = 0.25;
            g_app.frame(dt);
            updateTitle();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN: {
            SetFocus(hwnd);
            SetCapture(hwnd);
            int btn = msg == WM_LBUTTONDOWN ? 1 : (msg == WM_RBUTTONDOWN ? 2 : 3);
            g_app.mouseDown((int)std::lround(GET_X_LPARAM_SAFE(lp) / g_scale),
                            (int)std::lround(GET_Y_LPARAM_SAFE(lp) / g_scale), btn, currentMods());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP: {
            ReleaseCapture();
            int btn = msg == WM_LBUTTONUP ? 1 : (msg == WM_RBUTTONUP ? 2 : 3);
            g_app.mouseUp((int)std::lround(GET_X_LPARAM_SAFE(lp) / g_scale),
                          (int)std::lround(GET_Y_LPARAM_SAFE(lp) / g_scale), btn, currentMods());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            g_app.mouseMove((int)std::lround(GET_X_LPARAM_SAFE(lp) / g_scale),
                            (int)std::lround(GET_Y_LPARAM_SAFE(lp) / g_scale), currentMods());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT p;
            p.x = GET_X_LPARAM_SAFE(lp);
            p.y = GET_Y_LPARAM_SAFE(lp);
            ScreenToClient(hwnd, &p);
            int delta = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
            g_app.wheel((int)std::lround(p.x / g_scale), (int)std::lround(p.y / g_scale), delta, currentMods());
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)lp;
            mmi->ptMinTrackSize.x = (LONG)(820 * g_scale);
            mmi->ptMinTrackSize.y = (LONG)(560 * g_scale);
            return 0;
        }
        case WM_SETCURSOR: {
            if (LOWORD(lp) == HTCLIENT) {
                if (g_app.placing) g_platform.setCursor(2);
                else if (g_app.dragMode == 4) g_platform.setCursor(3);
                else g_platform.setCursor(0);
                return TRUE;
            }
            break;
        }
        case WM_KEYDOWN: {
            Mods m = currentMods();
            Key k = Key::None;
            switch (wp) {
                case VK_ESCAPE: k = Key::Esc; break;
                case VK_RETURN: k = Key::Enter; break;
                case VK_BACK: k = Key::Backspace; break;
                case VK_DELETE: k = Key::Delete; break;
                case VK_LEFT: k = Key::Left; break;
                case VK_RIGHT: k = Key::Right; break;
                case VK_UP: k = Key::Up; break;
                case VK_DOWN: k = Key::Down; break;
                default: break;
            }
            if (k != Key::None) {
                g_app.keyDown(k, m);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            int ch = 0;
            if (wp >= 'A' && wp <= 'Z') ch = (int)wp - 'A' + 'a';
            else if (wp >= '0' && wp <= '9') ch = (int)wp;
            else if (wp == VK_SPACE) ch = ' ';
            else if (wp == VK_OEM_PLUS || wp == VK_ADD) ch = '+';
            else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) ch = '-';
            else if (wp == VK_F1) {
                if (g_app.modal == Modal::None) {
                    g_app.modal = Modal::Help;
                    g_app.helpScroll = 0;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (ch) {
                g_app.shortcut(ch, m);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;
        }
        case WM_CHAR: {
            wchar_t wc = (wchar_t)wp;
            if (wc >= 0xD800 && wc <= 0xDBFF) {
                g_highSurrogate = true;
                g_surrogate = wc;
                return 0;
            }
            unsigned cp = (unsigned)wc;
            if (wc >= 0xDC00 && wc <= 0xDFFF && g_highSurrogate) {
                cp = 0x10000 + (((unsigned)g_surrogate - 0xD800) << 10) + ((unsigned)wc - 0xDC00);
                g_highSurrogate = false;
            }
            if (cp >= 32 && cp != 127) g_app.keyChar(cp);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE:
            if (g_app.dirty) {
                int r = MessageBoxW(hwnd, L"В схеме есть несохранённые изменения. Сохранить перед выходом?",
                                    L"Logic Sandbox", MB_YESNOCANCEL | MB_ICONQUESTION);
                if (r == IDCANCEL) return 0;
                if (r == IDYES) {
                    g_app.saveSheet(false);
                    if (g_app.dirty) return 0;   // save dialog was cancelled
                }
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmd) {
    SetProcessDPIAware();
    GdiplusStartupInput si;
    ULONG_PTR token = 0;
    GdiplusStartup(&token, &si, nullptr);

    {
        HDC screen = GetDC(nullptr);
        int dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(nullptr, screen);
        g_scale = dpi / 96.0f;
        if (g_scale < 0.75f) g_scale = 0.75f;
        if (g_scale > 3.0f) g_scale = 3.0f;
    }

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"LogicSandboxWindow";
    if (!RegisterClassExW(&wc)) return 1;

    int ww = (int)(1420 * g_scale), wh = (int)(880 * g_scale);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (ww > sw - 60) ww = sw - 60;
    if (wh > sh - 80) wh = sh - 80;

    g_hwnd = CreateWindowExW(0, L"LogicSandboxWindow", L"Logic Sandbox", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                             CW_USEDEFAULT, ww, wh, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;

    g_app.init(&g_platform);
    ShowWindow(g_hwnd, nCmd);
    UpdateWindow(g_hwnd);

    g_lastTick = GetTickCount64();
    SetTimer(g_hwnd, 1, 16, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_backDC) DeleteDC(g_backDC);
    if (g_back) DeleteObject(g_back);
    GdiplusShutdown(token);
    return 0;
}
