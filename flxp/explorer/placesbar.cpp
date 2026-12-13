// XP's places bar (placesbar.h): a window of its own drawn as comdlg32's ctl1 toolbar under the "Placesbar" sub-app.
#define NOMINMAX
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "placesbar.h"
#include "shell/apps.h"
#include "shell/bookmarks.h"
#include "shell/config.h"
#include "shell/util.h"
#include "uxtheme.h"
#include "vssym32.h"
#include "commctrl.h"

namespace placesbar {

static std::u16string W(const std::string& s) { return w32::utf16_of(s.c_str()); }

enum { WM_CHECKED = WM_APP + 0x51, TIMER_BOOKMARKS = 1, CMD_OPEN = 1, CMD_NEWWINDOW, CMD_REMOVE };

// whether the bookmarks' folders are there, asked off the window's thread (a thread a folder: one on a server that does
// not answer holds its own); the window gone, the answers go nowhere
struct Checks {
    std::mutex lock;
    HWND h = nullptr;
    unsigned gen = 0;
    std::vector<std::pair<std::string, bool>> done;   // path, there
};

struct Entry {
    Place p;
    bool bookmark = false;
    std::string uri;
    int there = -1;             // a bookmark's folder: -1 not known yet, 0 gone, 1 there
};

struct Bar {
    HWND h = nullptr, tip = nullptr;
    Host host;
    std::vector<Place> places;
    std::vector<Entry> items;
    HFONT font = nullptr;
    HTHEME theme = nullptr;
    int line = 13, entry_h = 0, scroll = 0;
    bool auto_h = true;
    int hot = -1, down = -1, focus = 0;
    bool tracking = false, sizing = false;
    struct stat bm_stat = {};
    std::shared_ptr<Checks> checks = std::make_shared<Checks>();
};

static bool trace() { static bool t = getenv("FLXP_TRACE_PLACESBAR") != nullptr; return t; }
static Bar* bar_of(HWND h) { return (Bar*)GetWindowLongPtrW(h, GWLP_USERDATA); }

std::vector<Place> standard_places()
{
    return { { "My Recent Documents", "::recent", "recent" }, { "Desktop", "::desktop", "desktop" },
             { "Home", shell::home_dir(), "home" }, { "My Computer", "::computer", "computer" } };
}

// the dialog base units of a font (GdiGetCharDimensions: the average of the alphabet's widths, the height)
static SIZE base_units(HWND any, HFONT font)
{
    HDC dc = GetDC(any);
    HGDIOBJ old = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));
    static const WCHAR abc[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    SIZE s = {};
    GetTextExtentPoint32W(dc, abc, 52, &s);
    TEXTMETRICW tm = {};
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, old);
    ReleaseDC(any, dc);
    SIZE u = { (s.cx / 26 + 1) / 2, tm.tmHeight };
    if (u.cx <= 0) u.cx = 6;
    if (u.cy <= 0) u.cy = 13;
    return u;
}

SIZE template_size(HWND any, HFONT font)
{
    SIZE u = base_units(any, font);
    return { MulDiv(58, u.cx, 4), MulDiv(208, u.cy, 8) };
}

static void read_stat(struct stat& st)
{
    memset(&st, 0, sizeof st);
    if (stat(shell::bookmarks_path().c_str(), &st) != 0) memset(&st, 0, sizeof st);
}

static void check(Bar* b)
{
    unsigned gen;
    {
        std::lock_guard<std::mutex> l(b->checks->lock);
        gen = ++b->checks->gen;
        b->checks->done.clear();
    }
    for (const Entry& e : b->items) {
        if (!e.bookmark) continue;
        std::shared_ptr<Checks> c = b->checks;
        std::string path = e.p.path;
        std::thread([c, path, gen] {
            struct stat st;
            bool there = stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
            std::lock_guard<std::mutex> l(c->lock);
            if (!c->h || c->gen != gen) return;
            c->done.push_back({ path, there });
            PostMessageW(c->h, WM_CHECKED, 0, 0);
        }).detach();
    }
}

static void layout(Bar* b);

static void load(Bar* b)
{
    b->items.clear();
    for (const Place& p : b->places) { Entry e; e.p = p; b->items.push_back(e); }
    for (const shell::Bookmark& bm : shell::load_bookmarks()) {
        std::string p = bm.path();
        if (p.empty()) continue;   // (sftp:// and the like: not browsable here)
        Entry e;
        e.p = { bm.display_name(), p, "folder" };
        e.bookmark = true;
        e.uri = bm.uri;
        b->items.push_back(e);
    }
    read_stat(b->bm_stat);
    b->hot = b->down = -1;
    if (b->focus >= (int)b->items.size()) b->focus = (int)b->items.size() - 1;
    if (b->focus < 0) b->focus = 0;
    if (trace()) {
        std::string s;
        for (const Entry& e : b->items) s += (s.empty() ? "" : "|") + e.p.name;
        fprintf(stderr, "placesbar: %s\n", s.c_str());
        fflush(stderr);
    }
    check(b);
    layout(b);
    InvalidateRect(b->h, nullptr, FALSE);
}

// ---- the look ----------------------------------------------------------------------------

static void restyle(Bar* b)
{
    if (b->theme) CloseThemeData(b->theme);
    b->theme = OpenThemeData(b->h, L"Toolbar");
    // XP: themed, no client edge (the style's bar has its own); classic, the template's WS_EX_CLIENTEDGE
    LONG_PTR ex = GetWindowLongPtrW(b->h, GWL_EXSTYLE);
    LONG_PTR want = b->theme ? (ex & ~WS_EX_CLIENTEDGE) : (ex | WS_EX_CLIENTEDGE);
    if (want != ex) {
        SetWindowLongPtrW(b->h, GWL_EXSTYLE, want);
        SetWindowPos(b->h, nullptr, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    HDC dc = GetDC(b->h);
    HGDIOBJ old = SelectObject(dc, b->font);
    TEXTMETRICW tm = {};
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, old);
    ReleaseDC(b->h, dc);
    b->line = tm.tmHeight > 0 ? tm.tmHeight : 13;
    if (b->auto_h) {   // a fifth of the template's height inside the bar (XP's five places fill it)
        int total = template_size(b->h, b->font).cy;
        if (!b->theme) total -= 2 * GetSystemMetrics(SM_CYEDGE);
        b->entry_h = std::max(total / 5, 32 + 2 * b->line + 8);
    }
}

static int content_h(const Bar* b) { return (int)b->items.size() * b->entry_h; }

static RECT entry_rect(const Bar* b, int i)
{
    RECT rc;
    GetClientRect(b->h, &rc);
    RECT r = { 0, i * b->entry_h - b->scroll, rc.right, (i + 1) * b->entry_h - b->scroll };
    return r;
}

static void update_tip(Bar* b)
{
    if (!b->tip) return;
    TTTOOLINFOW ti = {};
    ti.cbSize = sizeof ti;
    ti.hwnd = b->h;
    ti.uId = 1;
    std::u16string t;
    if (b->hot >= 0 && b->hot < (int)b->items.size()) {
        const Place& p = b->items[(size_t)b->hot].p;
        t = W(!p.path.empty() && p.path[0] == '/' ? p.path : p.name);
        ti.rect = entry_rect(b, b->hot);
    }
    ti.lpszText = (LPWSTR)t.c_str();
    SendMessageW(b->tip, TTM_POP, 0, 0);
    SendMessageW(b->tip, TTM_NEWTOOLRECTW, 0, (LPARAM)&ti);
    SendMessageW(b->tip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
}

static void layout(Bar* b)
{
    if (b->sizing) return;
    b->sizing = true;
    RECT rc;
    GetClientRect(b->h, &rc);
    int total = content_h(b);
    bool need = total > rc.bottom;
    SCROLLINFO si = {};
    si.cbSize = sizeof si;
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
    ShowScrollBar(b->h, SB_VERT, need);
    GetClientRect(b->h, &rc);
    int most = std::max(0, total - (int)rc.bottom);
    b->scroll = std::max(0, std::min(b->scroll, most));
    si.nMin = 0;
    si.nMax = need ? total - 1 : 0;
    si.nPage = need ? (UINT)rc.bottom : 0;
    si.nPos = b->scroll;
    if (need) SetScrollInfo(b->h, SB_VERT, &si, TRUE);
    b->sizing = false;
}

static void scroll_to(Bar* b, int pos)
{
    RECT rc;
    GetClientRect(b->h, &rc);
    int most = std::max(0, content_h(b) - (int)rc.bottom);
    pos = std::max(0, std::min(pos, most));
    if (pos == b->scroll) return;
    b->scroll = pos;
    SCROLLINFO si = {};
    si.cbSize = sizeof si;
    si.fMask = SIF_POS;
    si.nPos = pos;
    SetScrollInfo(b->h, SB_VERT, &si, TRUE);
    InvalidateRect(b->h, nullptr, FALSE);
}

static void show_entry(Bar* b, int i)
{
    RECT rc;
    GetClientRect(b->h, &rc);
    int top = i * b->entry_h, bottom = top + b->entry_h;
    if (top < b->scroll) scroll_to(b, top);
    else if (bottom > b->scroll + rc.bottom) scroll_to(b, bottom - (int)rc.bottom);
}

static void draw_entry(Bar* b, HDC dc, int i, const std::string& current)
{
    const Entry& e = b->items[(size_t)i];
    RECT rc = entry_rect(b, i);
    bool hot = i == b->hot, pressed = hot && i == b->down, on = !current.empty() && e.p.path == current;
    bool gone = e.bookmark && e.there == 0;
    COLORREF text = GetSysColor(COLOR_HIGHLIGHTTEXT);
    int push = 0;
    if (b->theme) {
        int state = on ? (hot ? TS_HOTCHECKED : TS_CHECKED) : pressed ? TS_PRESSED : hot ? TS_HOT : TS_NORMAL;
        if (state != TS_NORMAL) DrawThemeBackground(b->theme, dc, TP_BUTTON, state, &rc, nullptr);
        if (FAILED(GetThemeColor(b->theme, TP_BUTTON, state, TMT_TEXTCOLOR, &text))) text = GetSysColor(COLOR_BTNTEXT);
        if (gone) text = GetSysColor(COLOR_GRAYTEXT);
    } else {
        if (pressed || on || hot) {   // XP's classic bar: raised under the pointer, sunken pressed or checked
            bool sunken = pressed || on;
            HPEN hi = CreatePen(PS_SOLID, 1, GetSysColor(sunken ? COLOR_3DDKSHADOW : COLOR_BTNHIGHLIGHT));
            HPEN lo = CreatePen(PS_SOLID, 1, GetSysColor(sunken ? COLOR_BTNHIGHLIGHT : COLOR_3DDKSHADOW));
            HGDIOBJ op = SelectObject(dc, hi);
            MoveToEx(dc, rc.left, rc.bottom - 1, nullptr); LineTo(dc, rc.left, rc.top); LineTo(dc, rc.right - 1, rc.top);
            SelectObject(dc, lo);
            LineTo(dc, rc.right - 1, rc.bottom - 1); LineTo(dc, rc.left - 1, rc.bottom - 1);
            SelectObject(dc, op);
            DeleteObject(hi); DeleteObject(lo);
            if (sunken) push = 1;
        }
        if (gone) text = GetSysColor(COLOR_3DLIGHT);
    }
    // the icon and up to two lines of text, centred as a block
    std::u16string n = W(e.p.name);
    HGDIOBJ of = SelectObject(dc, b->font);
    RECT calc = { 0, 0, rc.right - rc.left - 4, 0 };
    DrawTextW(dc, (LPCWSTR)n.c_str(), (int)n.size(), &calc, DT_CALCRECT | DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    int lines = calc.bottom > b->line ? 2 : 1;
    int block = 32 + 2 + lines * b->line;
    int top = rc.top + std::max(2, (int)(rc.bottom - rc.top - block) / 2);
    HIMAGELIST il = b->host.images ? b->host.images(b->host.ctx) : nullptr;
    if (il && b->host.icon) {
        int img = b->host.icon(b->host.ctx, e.p.icon);
        int x = rc.left + (rc.right - rc.left - 32) / 2 + push;
        ImageList_Draw(il, img, dc, x, top + push, ILD_TRANSPARENT | (gone ? ILD_BLEND50 : 0));
    }
    RECT tr = { rc.left + 2 + push, top + 32 + 2 + push, rc.right - 2 + push, 0 };
    tr.bottom = tr.top + lines * b->line;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, text);
    DrawTextW(dc, (LPCWSTR)n.c_str(), (int)n.size(), &tr, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, of);
    if (i == b->focus && GetFocus() == b->h) { RECT f = rc; InflateRect(&f, -2, -2); DrawFocusRect(dc, &f); }
}

static void paint(Bar* b, HDC dc)
{
    RECT rc;
    GetClientRect(b->h, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ ob = SelectObject(mem, bmp);
    if (b->theme) DrawThemeBackground(b->theme, mem, 0, 0, &rc, nullptr);
    else { HBRUSH br = CreateSolidBrush(GetSysColor(COLOR_BTNSHADOW)); FillRect(mem, &rc, br); DeleteObject(br); }
    std::string current = b->host.current ? b->host.current(b->host.ctx) : "";
    for (int i = 0; i < (int)b->items.size(); i++) {
        RECT r = entry_rect(b, i);
        if (r.bottom <= 0 || r.top >= rc.bottom) continue;
        draw_entry(b, mem, i, current);
    }
    BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
}

// ---- what it does ------------------------------------------------------------------------

static int hit(const Bar* b, POINT pt)
{
    RECT rc;
    GetClientRect(b->h, &rc);
    if (pt.x < 0 || pt.x >= rc.right || pt.y < 0 || pt.y >= rc.bottom) return -1;
    int i = (pt.y + b->scroll) / std::max(1, b->entry_h);
    return i >= 0 && i < (int)b->items.size() ? i : -1;
}

static void set_hot(Bar* b, int i)
{
    if (i == b->hot) return;
    b->hot = i;
    update_tip(b);
    InvalidateRect(b->h, nullptr, FALSE);
}

static void open(Bar* b, int i, bool new_window = false)
{
    if (i < 0 || i >= (int)b->items.size()) return;
    std::string path = b->items[(size_t)i].p.path;
    if (trace()) { fprintf(stderr, "placesbar: open %s\n", path.c_str()); fflush(stderr); }
    if (new_window) {
        std::string err;
        shell::spawn({ shell::self_exe(), path }, shell::home_dir(), &err);
        return;
    }
    if (b->host.navigate) b->host.navigate(b->host.ctx, path);
}

static void remove_bookmark(Bar* b, const std::string& uri)
{
    std::vector<shell::Bookmark> list = shell::load_bookmarks();
    for (size_t k = 0; k < list.size(); k++)
        if (list[k].uri == uri) { list.erase(list.begin() + (long)k); break; }
    shell::save_bookmarks(list);
    load(b);
}

static void menu(Bar* b, int i, POINT screen)
{
    if (i < 0 || i >= (int)b->items.size()) return;
    Entry e = b->items[(size_t)i];   // (the menu's loop runs the timer: the list may be read again meanwhile)
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, CMD_OPEN, L"&Open");
    if (b->host.new_window) AppendMenuW(m, MF_STRING, CMD_NEWWINDOW, L"Open in New &Window");
    SetMenuDefaultItem(m, CMD_OPEN, FALSE);
    if (e.bookmark) {
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING, CMD_REMOVE, L"&Remove Bookmark");
    }
    set_hot(b, i);
    int cmd = TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, screen.x, screen.y, 0, b->h, nullptr);
    DestroyMenu(m);
    set_hot(b, -1);
    int k = -1;   // the entry again, by what it was
    for (int j = 0; j < (int)b->items.size(); j++)
        if (b->items[(size_t)j].p.path == e.p.path && b->items[(size_t)j].bookmark == e.bookmark) { k = j; break; }
    switch (cmd) {
    case CMD_OPEN: open(b, k); break;
    case CMD_NEWWINDOW: open(b, k, true); break;
    case CMD_REMOVE: remove_bookmark(b, e.uri); break;
    }
}

static void move_focus(Bar* b, int i)
{
    if (b->items.empty()) return;
    b->focus = std::max(0, std::min(i, (int)b->items.size() - 1));
    show_entry(b, b->focus);
    InvalidateRect(b->h, nullptr, FALSE);
}

// FLXP_TRACE_PLACESBAR: where it is in its top-level window (the tests click there)
static void trace_where(Bar* b)
{
    if (!trace()) return;
    RECT rc;
    GetClientRect(b->h, &rc);
    POINT o = { 0, 0 };
    MapWindowPoints(b->h, GetAncestor(b->h, GA_ROOT), &o, 1);
    fprintf(stderr, "placesbar: at %ld,%ld %ldx%ld entries %d\n", (long)o.x, (long)o.y, (long)rc.right, (long)rc.bottom, b->entry_h);
    fflush(stderr);
}

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    Bar* b = bar_of(h);
    if (!b) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
    case WM_SIZE:
        layout(b);
        InvalidateRect(h, nullptr, FALSE);
        trace_where(b);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        paint(b, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
        restyle(b);
        layout(b);
        InvalidateRect(h, nullptr, TRUE);
        return 0;
    case WM_SETFONT:
        b->font = (HFONT)wp;
        restyle(b);
        layout(b);
        if (LOWORD(lp)) InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_GETFONT:
        return (LRESULT)b->font;
    case WM_MOUSEMOVE: {
        if (!b->tracking) {
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
            b->tracking = true;
        }
        POINT pt = { (SHORT)LOWORD(lp), (SHORT)HIWORD(lp) };
        set_hot(b, hit(b, pt));
        return 0;
    }
    case WM_MOUSELEAVE:
        b->tracking = false;
        if (GetCapture() != h) set_hot(b, -1);
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt = { (SHORT)LOWORD(lp), (SHORT)HIWORD(lp) };
        b->down = hit(b, pt);
        if (b->down >= 0) { b->focus = b->down; SetCapture(h); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT pt = { (SHORT)LOWORD(lp), (SHORT)HIWORD(lp) };
        int was = b->down;
        b->down = -1;
        if (GetCapture() == h) ReleaseCapture();
        InvalidateRect(h, nullptr, FALSE);
        if (was >= 0 && hit(b, pt) == was) open(b, was);
        return 0;
    }
    case WM_RBUTTONUP: {   // (DefWindowProc would make it WM_CONTEXTMENU, but the entry is the one under the pointer)
        POINT pt = { (SHORT)LOWORD(lp), (SHORT)HIWORD(lp) };
        int i = hit(b, pt);
        ClientToScreen(h, &pt);
        if (i >= 0) { b->focus = i; menu(b, i, pt); }
        return 0;
    }
    case WM_CONTEXTMENU: {
        POINT pt = { (SHORT)LOWORD(lp), (SHORT)HIWORD(lp) };
        int i = b->focus;
        if (pt.x == -1 && pt.y == -1) {   // the keyboard: at the focused entry
            RECT r = entry_rect(b, i);
            pt = { r.left + 8, r.top + 8 };
            ClientToScreen(h, &pt);
        } else {
            POINT c = pt;
            ScreenToClient(h, &c);
            i = hit(b, c);
        }
        menu(b, i, pt);
        return 0;
    }
    case WM_MOUSEWHEEL:
        scroll_to(b, b->scroll - (SHORT)HIWORD(wp) / 120 * b->entry_h);
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO si = {};
        si.cbSize = sizeof si;
        si.fMask = SIF_ALL;
        GetScrollInfo(h, SB_VERT, &si);
        int pos = b->scroll;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= b->entry_h; break;
        case SB_LINEDOWN: pos += b->entry_h; break;
        case SB_PAGEUP: pos -= (int)si.nPage; break;
        case SB_PAGEDOWN: pos += (int)si.nPage; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = content_h(b); break;
        }
        scroll_to(b, pos);
        return 0;
    }
    case WM_GETDLGCODE: {
        LRESULT r = DLGC_WANTARROWS;
        MSG* m = (MSG*)lp;
        if (m && m->message == WM_KEYDOWN && (m->wParam == VK_RETURN || m->wParam == VK_SPACE)) r |= DLGC_WANTMESSAGE;
        return r;
    }
    case WM_KEYDOWN:
        switch (wp) {
        case VK_UP: move_focus(b, b->focus - 1); return 0;
        case VK_DOWN: move_focus(b, b->focus + 1); return 0;
        case VK_HOME: move_focus(b, 0); return 0;
        case VK_END: move_focus(b, (int)b->items.size() - 1); return 0;
        case VK_PRIOR: move_focus(b, b->focus - 4); return 0;
        case VK_NEXT: move_focus(b, b->focus + 4); return 0;
        case VK_RETURN: case VK_SPACE: open(b, b->focus); return 0;
        case VK_DELETE:
            if (b->focus >= 0 && b->focus < (int)b->items.size() && b->items[(size_t)b->focus].bookmark)
                remove_bookmark(b, b->items[(size_t)b->focus].uri);
            return 0;
        }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_TIMER:
        if (wp == TIMER_BOOKMARKS) {   // other programs change the bookmarks too
            struct stat st;
            read_stat(st);
            if (st.st_mtime != b->bm_stat.st_mtime || st.st_size != b->bm_stat.st_size || st.st_ino != b->bm_stat.st_ino) load(b);
            return 0;
        }
        break;
    case WM_CHECKED: {
        std::vector<std::pair<std::string, bool>> got;
        {
            std::lock_guard<std::mutex> l(b->checks->lock);
            got.swap(b->checks->done);
        }
        bool any = false;
        for (const auto& g : got)
            for (Entry& e : b->items)
                if (e.bookmark && e.p.path == g.first && e.there != (g.second ? 1 : 0)) {
                    e.there = g.second ? 1 : 0;
                    any = true;
                    if (trace() && !g.second) { fprintf(stderr, "placesbar: gone %s\n", g.first.c_str()); fflush(stderr); }
                }
        if (any) InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_NCDESTROY: {
        KillTimer(h, TIMER_BOOKMARKS);
        {
            std::lock_guard<std::mutex> l(b->checks->lock);
            b->checks->h = nullptr;
        }
        if (b->theme) CloseThemeData(b->theme);
        if (b->tip) DestroyWindow(b->tip);
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        delete b;
        break;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND create(HWND parent, int id, const RECT& r, const Host& host, const std::vector<Place>& places, HFONT font, int entry_h)
{
    static bool registered;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = proc;
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"flxp_placesbar";
        wc.style = CS_DBLCLKS;
        RegisterClassW(&wc);
        registered = true;
    }
    HWND h = CreateWindowExW(0, L"flxp_placesbar", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS,
        r.left, r.top, r.right - r.left, r.bottom - r.top, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    if (!h) return nullptr;
    Bar* b = new Bar;
    b->h = h;
    b->host = host;
    b->places = places;
    b->font = font ? font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    b->auto_h = entry_h <= 0;
    b->entry_h = entry_h;
    b->checks->h = h;
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b);
    SetWindowTheme(h, L"Placesbar", nullptr);
    restyle(b);
    // the window keeps its outer size when the client edge comes or goes
    SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    b->tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, h,
                             nullptr, nullptr, nullptr);
    if (b->tip) {
        TTTOOLINFOW ti = {};
        ti.cbSize = sizeof ti;
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = h;
        ti.uId = 1;
        ti.lpszText = (LPWSTR)u"";
        SendMessageW(b->tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
    load(b);
    trace_where(b);
    SetTimer(h, TIMER_BOOKMARKS, 1000, nullptr);
    return h;
}

int width(HWND bar, int height)
{
    Bar* b = bar_of(bar);
    if (!b) return 0;
    int w = template_size(bar, b->font).cx;
    int inner = height - (b->theme ? 0 : 2 * GetSystemMetrics(SM_CYEDGE));
    return content_h(b) > inner ? w + GetSystemMetrics(SM_CXVSCROLL) : w;
}

void folder_changed(HWND bar) { if (bar_of(bar)) InvalidateRect(bar, nullptr, FALSE); }

void bookmarks_changed(HWND bar) { if (Bar* b = bar_of(bar)) load(b); }

std::vector<Place> entries(HWND bar)
{
    std::vector<Place> out;
    if (Bar* b = bar_of(bar)) for (const Entry& e : b->items) out.push_back(e.p);
    return out;
}

} // namespace placesbar
