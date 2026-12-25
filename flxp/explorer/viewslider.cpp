// The XP-extended look's Views drop-down (viewslider.h).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "viewslider.h"
#include "commands.h"
#include "uxtheme.h"
#include "vssym32.h"

namespace viewslider {

namespace {

struct Row { const wchar_t* text; int px; int cmd; };   // px: an Icons stop; cmd: a discrete view
const Row ROWS[] = {
    { L"Extra Large Icons", 256, 0 }, { L"Large Icons", 96, 0 }, { L"Medium Icons", 48, 0 }, { L"Small Icons", 16, 0 },
    { L"List", 0, ID_VIEW_LIST }, { L"Details", 0, ID_VIEW_DETAILS }, { L"Tiles", 0, ID_VIEW_TILES },
    { L"Thumbnails", 0, ID_VIEW_THUMBNAILS },
};
const int NROWS = (int)(sizeof ROWS / sizeof ROWS[0]), NSTOPS = 4;
const int PAD = 3, SLIDER_W = 26, SEP_H = 7, TEXT_PAD = 6, THUMB_W = 14, THUMB_H = 7;

browser::Browser* g_b;
HWND g_pop;
HFONT g_font;
int g_row_h = 22, g_w = 170;
int g_hot = -1;
bool g_drag;
int g_px;               // the Icons size the thumb shows (0: the view is not Icons)
int g_chosen;           // the command to return

int row_top(int i) { return PAD + i * g_row_h + (i >= NSTOPS ? SEP_H : 0); }
int row_mid(int i) { return row_top(i) + g_row_h / 2; }
int height() { return row_top(NROWS) + PAD; }

// the thumb's y for an Icons size: logarithmic between the stops it lies between
int y_of_px(int px)
{
    if (px >= ROWS[0].px) return row_mid(0);
    for (int i = 0; i + 1 < NSTOPS; i++) {
        int a = ROWS[i].px, b = ROWS[i + 1].px;
        if (px <= a && px >= b) {
            double t = log((double)a / px) / log((double)a / b);
            return row_mid(i) + (int)lround(t * (row_mid(i + 1) - row_mid(i)));
        }
    }
    return row_mid(NSTOPS - 1);
}

int px_of_y(int y)
{
    if (y <= row_mid(0)) return ROWS[0].px;
    for (int i = 0; i + 1 < NSTOPS; i++) {
        int y0 = row_mid(i), y1 = row_mid(i + 1);
        if (y >= y0 && y <= y1) {
            double t = (double)(y - y0) / (y1 - y0);
            int px = (int)lround(ROWS[i].px * pow((double)ROWS[i + 1].px / ROWS[i].px, t));
            for (int k = 0; k < NSTOPS; k++) if (abs(y - row_mid(k)) <= 2) return ROWS[k].px;   // the stops catch the thumb
            return px;
        }
    }
    return ROWS[NSTOPS - 1].px;
}

int row_at(int x, int y)
{
    if (x < 0 || x >= g_w) return -1;
    for (int i = 0; i < NROWS; i++) if (y >= row_top(i) && y < row_top(i) + g_row_h) return i;
    return -1;
}

void fill(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    RECT r = { x, y, x + w, y + h };
    FillRect(dc, &r, b);
    DeleteObject(b);
}

// the view shown now: the Icons size (g_px) or the discrete view's row
int current_row()
{
    int mv = browser::menu_view(*g_b);
    if (!g_b->zoomable) return mv == LVS_LIST ? 4 : mv == VIEW_THUMBNAILS ? 7 : -1;
    return mv == LVS_REPORT ? 5 : mv == VIEW_TILES ? 6 : -1;
}

void paint(HDC dc)
{
    RECT rc; GetClientRect(g_pop, &rc);
    HTHEME th = OpenThemeData(g_pop, L"Menu");
    if (th && IsThemePartDefined(th, MENU_POPUPBACKGROUND, 0)) DrawThemeBackground(th, dc, MENU_POPUPBACKGROUND, 0, &rc, nullptr);
    else FillRect(dc, &rc, GetSysColorBrush(COLOR_MENU));
    if (th) CloseThemeData(th);
    FrameRect(dc, &rc, GetSysColorBrush(COLOR_BTNSHADOW));
    HGDIOBJ of = SelectObject(dc, g_font);
    SetBkMode(dc, TRANSPARENT);
    int cur = current_row();
    for (int i = 0; i < NROWS; i++) {
        RECT tr = { PAD + SLIDER_W, row_top(i), g_w - PAD, row_top(i) + g_row_h };
        bool hot = i == g_hot && !g_drag;
        if (hot) fill(dc, tr.left - 2, tr.top, tr.right - tr.left + 2, g_row_h, GetSysColor(COLOR_HIGHLIGHT));
        SetTextColor(dc, GetSysColor(hot ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT));
        tr.left += TEXT_PAD;
        DrawTextW(dc, ROWS[i].text, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        if (i == cur) {   // a discrete view shown: the menu's radio dot in the slider's column
            int cx = PAD + SLIDER_W / 2, cy = row_mid(i);
            HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_MENUTEXT));
            HGDIOBJ ob = SelectObject(dc, b);
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc, cx - 3, cy - 3, cx + 4, cy + 4);
            SelectObject(dc, op); SelectObject(dc, ob);
            DeleteObject(b);
        }
    }
    // the separator under the Icons stops
    int sy = row_top(NSTOPS) - SEP_H / 2 - 1;
    fill(dc, PAD + SLIDER_W, sy, g_w - 2 * PAD - SLIDER_W, 1, GetSysColor(COLOR_BTNSHADOW));
    fill(dc, PAD + SLIDER_W, sy + 1, g_w - 2 * PAD - SLIDER_W, 1, GetSysColor(COLOR_BTNHIGHLIGHT));
    // the slider: a sunken track from the first stop to the last, a tick at each stop, the thumb at the Icons size
    int tx = PAD + SLIDER_W / 2, y0 = row_mid(0), y1 = row_mid(NSTOPS - 1);
    fill(dc, tx - 1, y0, 1, y1 - y0, GetSysColor(COLOR_BTNSHADOW));
    fill(dc, tx, y0, 1, y1 - y0, GetSysColor(COLOR_BTNHIGHLIGHT));
    for (int i = 0; i < NSTOPS; i++) fill(dc, tx + 5, row_mid(i), 4, 1, GetSysColor(COLOR_BTNSHADOW));
    if (g_px > 0) {
        int y = y_of_px(g_px);
        RECT t = { tx - THUMB_W / 2, y - THUMB_H / 2, tx + THUMB_W / 2, y - THUMB_H / 2 + THUMB_H };
        th = OpenThemeData(g_pop, L"Trackbar");
        if (th && IsThemePartDefined(th, TKP_THUMB, 0)) DrawThemeBackground(th, dc, TKP_THUMB, g_drag ? TUS_PRESSED : TUS_NORMAL, &t, nullptr);
        else DrawEdge(dc, &t, EDGE_RAISED, BF_RECT | BF_MIDDLE);
        if (th) CloseThemeData(th);
    }
    SelectObject(dc, of);
}

void size_to(int y)
{
    int px = px_of_y(y);
    if (px == g_px && g_b->zoomable && browser::menu_view(*g_b) == LVS_ICON) return;
    g_px = px;
    browser::set_view(*g_b, LVS_ICON | px << ZOOM_SHIFT);
    InvalidateRect(g_pop, nullptr, FALSE);
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int x = (SHORT)LOWORD(lp), y = (SHORT)HIWORD(lp);
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_drag) { size_to(y); return 0; }
        if (row_at(x, y) != g_hot) { g_hot = row_at(x, y); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_LBUTTONDOWN:
        if (x < PAD + SLIDER_W && y >= row_top(0) && y < row_top(NSTOPS)) {   // the slider: the thumb goes there and drags
            g_drag = true;
            SetCapture(h);
            size_to(y);
        }
        return 0;
    case WM_LBUTTONUP: {
        if (g_drag) { g_drag = false; ReleaseCapture(); InvalidateRect(h, nullptr, FALSE); return 0; }
        int r = row_at(x, y);
        if (r < 0) return 0;
        if (ROWS[r].px) size_to(row_mid(r));
        else g_chosen = ROWS[r].cmd;
        DestroyWindow(h);
        return 0;
    }
    case WM_DESTROY:
        g_pop = nullptr;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

} // namespace

int popup(browser::Browser& b, HWND owner, int x, int y)
{
    static bool registered;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = proc;
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"flxp_viewslider";
        RegisterClassW(&wc);
        registered = true;
    }
    g_b = &b;
    g_chosen = 0;
    g_hot = -1;
    g_drag = false;
    g_px = b.zoomable && browser::menu_view(b) == LVS_ICON ? browser::icon_px(b) : 0;
    // the menu font, its rows as a menu's (the font's height and 8 rows)
    NONCLIENTMETRICSW ncm = {}; ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g_font = CreateFontIndirectW(&ncm.lfMenuFont);
    HDC dc = GetDC(owner);
    HGDIOBJ of = SelectObject(dc, g_font);
    TEXTMETRICW tm = {};
    GetTextMetricsW(dc, &tm);
    int tw = 0;
    for (const Row& r : ROWS) {
        SIZE sz = {};
        GetTextExtentPoint32W(dc, r.text, lstrlenW(r.text), &sz);
        if (sz.cx > tw) tw = sz.cx;
    }
    SelectObject(dc, of);
    ReleaseDC(owner, dc);
    g_row_h = tm.tmHeight + 8 > 22 ? tm.tmHeight + 8 : 22;
    g_w = PAD + SLIDER_W + TEXT_PAD + tw + 24 + PAD;
    int hgt = height();
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (x + g_w > sw) x = sw - g_w;
    if (x < 0) x = 0;
    if (y + hgt > sh) y = sh - hgt;
    g_pop = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"flxp_viewslider", nullptr, WS_POPUP, x, y, g_w, hgt, owner,
                            nullptr, nullptr, nullptr);
    if (!g_pop) { DeleteObject(g_font); return 0; }
    ShowWindow(g_pop, SW_SHOWNA);
    if (getenv("FLXP_TRACE_LOOK"))   // where the rows are, for scripts: row i's middle is y + PAD + i * ROW (+ SEP after the stops)
        fprintf(stderr, "viewslider: at %d,%d %dx%d row %d first %d sep %d\n", x, y, g_w, hgt, g_row_h, row_mid(0), SEP_H);
    MSG msg;
    while (g_pop && GetMessageW(&msg, nullptr, 0, 0)) {
        bool ours = msg.hwnd == g_pop;
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN)) break;
        if (!ours && (msg.message == WM_LBUTTONDOWN || msg.message == WM_RBUTTONDOWN || msg.message == WM_MBUTTONDOWN ||
                      msg.message == WM_NCLBUTTONDOWN || msg.message == WM_NCRBUTTONDOWN)) break;   // eaten, as a menu's
        if (!ours && msg.message == WM_KEYDOWN) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_pop) DestroyWindow(g_pop);
    g_pop = nullptr;
    DeleteObject(g_font);
    g_font = nullptr;
    if (IsWindow(b.list)) SetFocus(b.list);
    return g_chosen;
}

}
