// mupf: lhde's document viewer (docs/USAGE.md "mupf"), an application on the public entry point (wux/wux.h, shell/shell.h,
// apps/app.mk; docs/APPLICATIONS.md).
//
//   mupf [FILE...]
//
// A window in the idiom of XP's programs: the menu bar (File, Edit, View, Go, Help), a toolbar of small buttons, the pages
// on mupdf's grey, the status bar; with several documents a tab bar, a document a tab ("the tabs" below). XP had no PDF viewer of its own; Acrobat Reader 6 (2003) is what one looked like
// there, and where mupf follows it (the page layouts, the keys, the black frame and shadow of a page) the names say so;
// where it follows mupdf (the grey, a page centred in the view) too; the toolbar's order and glyphs are mupf's taste, not
// a measured layout.
// Under the Longhorn themes the Explorer's header is above it all (shell/lhheader.h: "the Longhorn header" below).
//
// The window never waits on mupdf: the engine (engine.h) opens, renders and searches on its thread, and posts what it has;
// the view draws what the cache (layout.h) holds, a page at another zoom scaled until its rendering at this one arrives,
// white where nothing is yet. What is wanted is asked again on every scroll and zoom, so a page scrolled past is dropped
// from the engine's queue (its render aborted) before it costs anything.
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "wux/wux.h"
#include "shell/shell.h"
#include "explorer/lhbar.h"   // the Explorer's 4051 command bar under the header (docs/APPLICATIONS.md "mupf")
#include "lhde/settings.h"
#include "sys/sys.h"     // sys::watch_fd: the message loop reads the Markdown file's DirWatch (docs/APPLICATIONS.md)
#include "compile.h"
#include "engine.h"
#include "layout.h"
#include "markdown.h"
#include "uifont.h"
#include "resource.h"

WUX_RESOURCES(mupf_res, "apps/mupf/mupf.res");

using namespace mupf;

namespace {

const UINT WM_ENGINE = WM_APP + 1;
const UINT WM_TOC_SYNC = WM_APP + 2;   // the Contents tree's selection read again (after a branch closed over it)
const int CACHE_BUDGET = 64 << 20;     // the rendered pages kept (layout.h's Cache)
const int LINE = 40;                   // an arrow key's or a wheel notch's third, in pixels
const int PREFETCH_AHEAD = 2, PREFETCH_BEHIND = 1;
const int ID_TOOLBAR = 10, ID_STATUS = 11, ID_VIEW = 12, ID_PAGE_EDIT = 13, ID_TREE = 15, ID_FIND_EDIT = 16,
          ID_REBAR = 17, ID_MENUBAND = 18, ID_ERRORS = 19;
const int ERROR_LINES = 9;             // the compiler's pane: this many lines of its diagnostics
// the Contents pane: XP's Explorer bar (a title row with its close button over a tree, a splitter beside it); the sizes
// are mupf's
const int PANE_TITLE = 22, SPLITTER = 4, PANE_MIN = 80, PANE_DEFAULT = 200;
// the document's file written: read again once the writes have settled; a read that fails (a file caught half written)
// tried again RELOAD_TRIES times RELOAD_RETRY ms apart
const UINT_PTR TIMER_RELOAD = 100;    // + the tab's id
const int RELOAD_DELAY = 150, RELOAD_RETRY = 300, RELOAD_TRIES = 3;
// the view's timers: a reflowable document laid out again once the window's size has settled (a drag-resize lays it out
// once, not at every step); the middle button's autoscroll, a step a frame
const UINT_PTR TIMER_REFLOW = 2, TIMER_AUTOSCROLL = 3;
const int REFLOW_DELAY = 120, AUTOSCROLL_TICK = 16;
// mupdf's grey around the pages: mupdf's X11 viewer (the `mupdf` command) clears its window to 0x707070 (measured: its
// window beside a page, 112,112,112), darker than Acrobat 6's application workspace colour (128 under XP's styles)
const uint32_t WORKSPACE = 0xff707070;

// a place in the history: a document, its page and, for a place in another file, where the view was (-1: the page's top)
struct Place { std::string path; int page = 0, sx = -1, sy = -1; };

// Z_FIT_HEIGHT: mupdf's H, the page's height in the view whatever its width (no menu item: Fit Page is that or less)
enum ZoomMode { Z_CUSTOM, Z_FIT_PAGE, Z_FIT_WIDTH, Z_FIT_HEIGHT };

// A tab: a document with all that is its own (each tab its own engine thread, render cache, layout, scroll position,
// history, search and Contents tree; the window shows the active one: docs/USAGE.md "mupf")
struct Doc {
    int id = 0;                         // the window's number for it (engine_notify's, the timers')
    Engine* eng = nullptr;
    Cache* cache = nullptr;
    // the document
    uint32_t gen = 0;
    bool opened = false;
    std::string path, title, format, error;
    bool password_tried = false;        // the document was opened with a password (a FAILED one asks again)
    std::string password;               // the password it was opened with (a reload opens it with the same)
    int pages = 0;
    std::vector<SizeF> sizes;
    std::map<int, std::vector<Link>> links;
    // the view
    Mode mode = MODE_CONTINUOUS;
    bool cover = false;
    int rot = 0;
    ZoomMode zmode = Z_FIT_WIDTH;
    double zoom = 1;
    Layout lay;
    int sx = 0, sy = 0;
    // a reflowable document (Markdown, EPUB, ...): no page, white from edge to edge, laid out by the engine to the view's
    // width (flow_w points, asked again when the view's width changes: TIMER_REFLOW), always continuous and upright
    bool flow = false, relaying = false;
    float flow_w = 0;
    double flow_frac = 0;               // where the view was before a new layout, a fraction of the document's height
    int mode_before_flow = -1;          // the page layout chosen, given back when a paged document opens
    int current = 0;
    // the Contents pane: the document's outline in a tree (each tab its own, the active one's shown)
    HWND tree = nullptr;
    std::vector<TocItem> toc;
    std::vector<HTREEITEM> toc_items;   // the tree's row of each outline entry
    int toc_at = -1;                    // the entry the view is in, the crumbs' (-1: none)
    int toc_sel = -2;                   // the entry selected in the pane (-1: none; -2: not yet): toc_at or, when that is
                                        // in a collapsed branch, the nearest ancestor shown (follow_toc)
    int toc_chosen = -1, toc_chosen_sy = 0;   // the entry last gone to (a row, a crumb) and where that left the view
    // the search: its hits in page order, each a rectangle a line, the one shown
    struct Hit { int page = 0, index = 0; std::vector<RectF> rects; };
    struct {
        uint32_t id = 0;
        std::string needle;
        bool done = true;
        int searched = 0, current = -1;
        bool shown_first = false;
        std::vector<Hit> hits;
    } search;
    // history: pages left by a jump
    std::vector<Place> back_pages, fwd_pages;
    // a Markdown file (markdown.h): its title the first H1
    bool markdown = false;
    // every document is followed on disk: a write opens it again, the page, the scroll position and the zoom kept
    shell::DirWatch* watch = nullptr;   // the file's directory (an editor may write a new file and rename it over)
    long long file_stamp = -1;          // the file's mtime and size when read, to tell a change of it from its neighbours'
    bool reload = false;                // the open under way is the same file read again: the pages shown stay until it is in
    int reload_tries = 0;
    bool keep_history = false;          // the next open_doc keeps Back and Forward (a file followed)
    bool restore = false;               // once opened: to restore_at (a reload's view, Back to another file)
    Place restore_at;
    std::string restore_anchor;         // once opened: to this heading's anchor (a link to "other.md#part")
    // a typesetting source (compile.h): the compiler's PDF shown, its diagnostics in a pane under the pages
    Compiler comp;
    std::string source;                 // the .typ or .tex file ("": the document is what it is)
    std::string comp_out;               // the PDF, its real path
    std::string comp_status;            // what the compiler said last (the status bar's message part)
    std::string errors_text;            // the diagnostics of its last failed compile ("": none, the pane hidden)
    std::string message;                // the status bar's message part, shown while it is the active tab
    unsigned shown_at = 0;              // when it was last activated (share_cache: the oldest pages go first)
    HICON icon = nullptr;               // its file's icon on its tab (icon_for the file named)
    std::string icon_for;
};

struct App {
    HWND wnd = nullptr, toolbar = nullptr, status = nullptr, view = nullptr;
    HWND page_edit = nullptr;           // the status bar's page number, as an edit while it is typed in (page_nav)
    HFONT status_font = nullptr;
    int nav_pressed = 0;                // the page part's arrow held down: -1 previous, 1 next
    HINSTANCE res = nullptr;
    HACCEL accel = nullptr;
    HMENU menu = nullptr;
    HFONT font = nullptr;
    HIMAGELIST glyphs = nullptr;
    // the tabs, in the tab bar's order, and the one shown
    std::vector<Doc*> tabs;
    Doc* active = nullptr;
    int next_id = 1;
    unsigned shown_clock = 0;
    int vw = 0, vh = 0;                 // the view's size
    bool in_layout = false;
    // chrome
    bool show_toolbar = true, show_status = true, fullscreen = false;
    bool large_header = false;          // View > Large Header: the Explorer's size, else the Small one (sync_header)
    // flxp.ini's mupf_autoscroll: the middle button's autoscroll, on by default; 0 turns it off (for a TrackPoint whose
    // middle button scrolls in the X server, libinput's button scrolling, and still delivers a click on release)
    bool autoscroll_on = true;
    bool show_toc = false, splitting = false;
    int toc_w = PANE_DEFAULT;
    // the Longhorn header (shell/lhheader.h) under the Longhorn themes, the toolbar below it; none under the XP themes
    HWND header = nullptr;
    HWND rebar = nullptr;               // under the header: the menu band (the menu bar would lie above the header)
    std::string crumbs_for;             // what the crumbs were made of: the document and the outline entry
    RECT pane = {}, pane_close = {}, pane_locate = {};
    HTHEME toolbar_theme = nullptr;     // the style's Toolbar: the status bar's layout buttons' frames (none: classic)
    int layout_pressed = -1;            // the status bar's layout button held down (0..4, -1 none)
    HWND find_edit = nullptr;           // the toolbar's Find box (the XP themes; a header without its search box)
    bool header_find = false;           // the Find box is the Longhorn header's search box
    // the back buffer
    HDC mem = nullptr;
    HBITMAP back = nullptr;
    uint32_t* bits = nullptr;
    int bw = 0, bh = 0;
    RECT clip = {};     // the paint's rectangle in the view: paint_view draws into the back buffer there and nowhere else
    FontFiles md_font;                  // Markdown's body faces, every tab's: the theme's UI font
    // the hand: a drag pans; a click on a link follows it
    bool panning = false, pan_moved = false;
    POINT pan_at = {};
    int pan_sx = 0, pan_sy = 0;
    int wheel = 0;
    int count = 0;                      // mupdf's count: the digits typed before g (123g: page 123)
    // the middle button's autoscroll (Firefox's): held and moved, or clicked and left on (sticky) until a click or a key
    bool autoscroll = false, auto_sticky = false, auto_moved = false;
    POINT auto_at = {}, auto_pt = {};   // where it began and where the pointer is, in the view
    DWORD auto_tick = 0;
    double auto_rx = 0, auto_ry = 0;    // the fractions of a pixel not scrolled yet
    HWND errors = nullptr;              // the compiler's pane (a read-only edit), shown while the tab's last compile failed
    bool errors_on = false;
    bool trace = false;
    std::string status_text[3], shown_trace, view_trace, scroll_trace;
};
App g;
// the tab worked on: the active one, or for a moment another (with_doc: its file written, its compiler's output)
Doc* doc = nullptr;
// the tab worked on is the one shown: the window's chrome (status bar, title, header, scroll bars) is its
bool fg() { return doc == g.active; }

int tab_index(const Doc* d)
{
    for (size_t i = 0; i < g.tabs.size(); i++) if (g.tabs[i] == d) return (int)i;
    return -1;
}

// the toolbar is a band on the menu band's row (under the Longhorn header: make_toolbar)
bool in_band() { return g.toolbar && GetParent(g.toolbar) == g.rebar && g.rebar; }
bool bar_drawn() { return in_band() && lhbar::enabled(); }   // lhbar draws the buttons (no TBSTATE_CHECKED: its dither)

bool band_checked(int id) { return (id == CMD_FIT_PAGE && doc->zmode == Z_FIT_PAGE) || (id == CMD_FIT_WIDTH && doc->zmode == Z_FIT_WIDTH); }


void trace(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void trace(const char* fmt, ...)
{
    if (!g.trace) return;
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

std::u16string W(const std::string& s) { return WuxWide(s); }
#define WS(s) ((LPCWSTR)W(s).c_str())
std::string base_of(const std::string& p) { size_t s = p.rfind('/'); return s == std::string::npos ? p : p.substr(s + 1); }

// ---- state -------------------------------------------------------------------------------------------------------------

std::string state_path()
{
    char buf[4096];
    return lhde_state_file("mupf.ini", buf, sizeof buf) ? buf : "";
}

int state_int(lhde_ini* ini, const char* sec, const char* key, int def)
{
    char buf[64];
    if (!ini || !lhde_ini_get(ini, sec, key, buf, sizeof buf) || !*buf) return def;
    return atoi(buf);
}

void save_state()
{
    if (g.fullscreen) return;
    WINDOWPLACEMENT wp = {};
    wp.length = sizeof wp;
    GetWindowPlacement(g.wnd, &wp);
    std::string p = state_path();
    if (p.empty()) return;
    lhde_ini* s = lhde_ini_load(p.c_str());
    if (!s) s = lhde_ini_new();
    if (!s) return;
    lhde_ini_header(s, "what mupf remembers (docs/USAGE.md \"mupf\"): where its window was, the bars and panes shown, the "
                       "page layout and zoom");
    auto put = [&](const char* sec, const char* k, long v) { char b[32]; snprintf(b, sizeof b, "%ld", v); lhde_ini_set(s, sec, k, b); };
    put("window", "x", wp.rcNormalPosition.left);
    put("window", "y", wp.rcNormalPosition.top);
    put("window", "width", wp.rcNormalPosition.right - wp.rcNormalPosition.left);
    put("window", "height", wp.rcNormalPosition.bottom - wp.rcNormalPosition.top);
    put("window", "maximized", wp.showCmd == SW_SHOWMAXIMIZED || (wp.flags & WPF_RESTORETOMAXIMIZED) ? 1 : 0);
    put("view", "toolbar", g.show_toolbar);
    lhde_ini_set(s, "view", "autoscroll", nullptr);   // (the switch is flxp.ini's mupf_autoscroll: a choice, not a memory)
    put("view", "statusbar", g.show_status);
    put("view", "contents", g.show_toc);
    put("view", "contents_width", g.toc_w);
    put("view", "large_header", g.large_header);
    put("view", "layout", doc->mode_before_flow >= 0 ? doc->mode_before_flow : doc->mode);
    put("view", "cover", doc->cover);
    put("view", "zoom_mode", doc->zmode);
    put("view", "zoom", lround(doc->zoom * 1000));
    lhde_ini_save(s, p.c_str());
    lhde_ini_free(s);
}

void load_state(int* x, int* y, int* w, int* h, bool* maxed)
{
    lhde_ini* st = lhde_ini_load(state_path().c_str());
    *x = state_int(st, "window", "x", CW_USEDEFAULT);
    *y = state_int(st, "window", "y", CW_USEDEFAULT);
    *w = std::max(300, state_int(st, "window", "width", 800));
    *h = std::max(200, state_int(st, "window", "height", 700));
    *maxed = state_int(st, "window", "maximized", 0) != 0;
    g.show_toolbar = state_int(st, "view", "toolbar", 1) != 0;
    g.show_status = state_int(st, "view", "statusbar", 1) != 0;
    g.show_toc = state_int(st, "view", "contents", 0) != 0;
    g.toc_w = std::max(PANE_MIN, state_int(st, "view", "contents_width", PANE_DEFAULT));
    g.large_header = state_int(st, "view", "large_header", 0) != 0;
    // (not mupf.ini's [view] autoscroll, which a build that had it off by default wrote into every mupf.ini it saved)
    g.autoscroll_on = shell::setting_flag("mupf_autoscroll", true);
    int m = state_int(st, "view", "layout", MODE_CONTINUOUS);
    doc->mode = m >= MODE_SINGLE && m <= MODE_CONTINUOUS_FACING ? (Mode)m : MODE_CONTINUOUS;
    doc->cover = state_int(st, "view", "cover", 0) != 0;
    int z = state_int(st, "view", "zoom_mode", Z_FIT_WIDTH);
    doc->zmode = z >= Z_CUSTOM && z <= Z_FIT_HEIGHT ? (ZoomMode)z : Z_FIT_WIDTH;
    doc->zoom = clamp_zoom(state_int(st, "view", "zoom", 1000) / 1000.0);
    if (st) lhde_ini_free(st);
}

// ---- the status bar and the title ------------------------------------------------------------------------------------

int layout_part_width();
const int NAV_ARROW = 16, NAV_PAD = 2;

// the status bar's parts, left to right: the message (the rest of the width), the page part (the arrows and "Page N of
// M" as wide as the page count needs), the layout buttons, the zoom ("1600%" and the size grip). In a narrow window the
// message part gives way first, then the others from the left.
void status_parts()
{
    if (!g.status) return;
    RECT rc;
    GetClientRect(g.status, &rc);
    HDC dc = GetDC(g.status);
    HGDIOBJ of = SelectObject(dc, g.status_font ? (HGDIOBJ)g.status_font : GetStockObject(DEFAULT_GUI_FONT));
    auto text_w = [&](const char* s) {
        SIZE sz = {};
        std::u16string w = W(s);
        GetTextExtentPoint32W(dc, (LPCWSTR)w.c_str(), (int)w.size(), &sz);
        return (int)sz.cx;
    };
    std::string digits(std::to_string(std::max(1, doc->pages)).size(), '8');   // (as wide as the widest page number)
    int page_w = text_w(("Page " + digits + " of " + digits).c_str()) + 2 * (NAV_ARROW + 2 * NAV_PAD) + 12;
    int zoom_w = text_w("1600%") + 12 + GetSystemMetrics(SM_CXVSCROLL);
    SelectObject(dc, of);
    ReleaseDC(g.status, dc);
    int w = rc.right;
    int z = std::max(20, w - zoom_w), l = std::max(10, z - layout_part_width()), p = std::max(5, l - page_w);
    int parts[4] = { p, l, z, -1 };
    int now[4] = {};
    if ((int)SendMessageW(g.status, SB_GETPARTS, 4, (LPARAM)now) == 4 && !memcmp(now, parts, sizeof parts)) return;
    SendMessageW(g.status, SB_SETPARTS, 4, (LPARAM)parts);
    SendMessageW(g.status, SB_SETTEXTW, 1 | SBT_OWNERDRAW, 0);
    SendMessageW(g.status, SB_SETTEXTW, 2 | SBT_OWNERDRAW, 0);
    SendMessageW(g.status, SB_SETTEXTW, 3, (LPARAM)WS(g.status_text[2]));
    if (g.page_edit && GetFocus() == g.page_edit) SetFocus(g.view);   // (the edit hides) the parts moved
}

void set_status(int part, const std::string& text)
{
    if (part == 0) doc->message = text;
    if (!fg()) return;   // (a tab in the background: its message shown when it is activated)
    if (g.status_text[part] == text) return;
    g.status_text[part] = text;
    // the page part is drawn by the window (page_nav: the arrows around the text); the layout buttons are the bar's part 2,
    // the zoom its last
    if (g.status) SendMessageW(g.status, SB_SETTEXTW, part == 1 ? 1 | SBT_OWNERDRAW : part == 2 ? 3 : part, part == 1 ? 0 : (LPARAM)WS(text));
    if (part == 1) status_parts();   // (the page part's width follows the page count)
    trace("status %s|%s|%s", g.status_text[0].c_str(), g.status_text[1].c_str(), g.status_text[2].c_str());
}

void update_header();
void configure_header();
void layout_chrome();
void follow_toc();

void update_page_box()
{
    char b[64];
    if (doc->opened) snprintf(b, sizeof b, "Page %d of %d", doc->current + 1, doc->pages);
    else b[0] = 0;
    set_status(1, b);
    int z = (int)lround(doc->zoom * 100);
    if (doc->opened) snprintf(b, sizeof b, "%d%%", z);
    else b[0] = 0;
    set_status(2, b);
    follow_toc();
    update_header();
}

// the document's name: the file's, a compiled source's (not its PDF's)
std::string doc_name() { return base_of(doc->source.empty() ? doc->path : doc->source); }

void tabs_changed();

// the window's title is the active tab's document; a tab's label is its document's name (tab_label)
void update_title()
{
    tabs_changed();
    if (!fg()) return;
    // a Markdown file's title is its first H1 (the page's own name, as a browser shows a README's), else the file's name
    std::string name = !doc->source.empty() ? base_of(doc->source) : doc->markdown && !doc->title.empty() ? doc->title : base_of(doc->path);
    std::string t = doc->opened || !doc->path.empty() || !doc->source.empty() ? name + " - mupf" : "mupf";
    SetWindowTextW(g.wnd, WS(t));
    trace("title %s", t.c_str());
}

// ---- layout and scrolling ----------------------------------------------------------------------------------------------

void request();

void view_size()
{
    RECT r;
    GetClientRect(g.view, &r);
    g.vw = std::max(1, (int)r.right);
    g.vh = std::max(1, (int)r.bottom);
}

// the trace of where the view is: "view X Y W H" (the view in root coordinates), "scroll SX SY PW PH" (in the plane)
void trace_where()
{
    if (!g.trace) return;
    POINT o = { 0, 0 };
    ClientToScreen(g.view, &o);
    char v[64], at[64];
    snprintf(v, sizeof v, "%d %d %d %d", (int)o.x, (int)o.y, g.vw, g.vh);
    snprintf(at, sizeof at, "%d %d %d %d", doc->sx, doc->sy, doc->lay.width, doc->lay.height);
    if (g.view_trace != v) trace("view %s", v);
    if (g.scroll_trace != at) trace("scroll %s", at);
    g.view_trace = v;
    g.scroll_trace = at;
}

void update_scrollbars()
{
    if (!fg()) return;
    SCROLLINFO si = {};
    si.cbSize = sizeof si;
    si.fMask = SIF_ALL | SIF_DISABLENOSCROLL;   // the vertical bar always there, as Acrobat's
    si.nMin = 0;
    si.nMax = doc->lay.height - 1;
    si.nPage = g.vh;
    si.nPos = doc->sy;
    SetScrollInfo(g.view, SB_VERT, &si, TRUE);
    si.fMask = SIF_ALL;
    si.nMax = (doc->lay.flow ? g.vw : doc->lay.width) - 1;   // a reflowable document never scrolls across: no bar
    si.nPage = g.vw;
    si.nPos = doc->lay.flow ? 0 : doc->sx;
    SetScrollInfo(g.view, SB_HORZ, &si, TRUE);
    trace_where();
}

// the scroll position within the plane (the pages and their margin: a drag, the wheel or a key stops at their edge); a
// reflowable document's column centred (wider than the view only until it is laid out again for it)
void clamp_scroll()
{
    if (doc->lay.flow) doc->sx = (doc->lay.width - g.vw) / 2;
    doc->sx = std::max(0, std::min(doc->sx, doc->lay.width - g.vw));
    doc->sy = std::max(0, std::min(doc->sy, doc->lay.height - g.vh));
}

// a reflowable document has no page to fit: Fit Width and Fit Page are its text at 100%, a zoom of its own its text larger
// or smaller (laid out again to the width, as a browser's zoom)
void compute_zoom()
{
    if (doc->flow) { if (doc->zmode != Z_CUSTOM) doc->zoom = 1; }
    else if (doc->zmode == Z_FIT_WIDTH) doc->zoom = fit_width(doc->sizes, doc->rot, doc->mode, doc->cover, doc->current, g.vw);
    else if (doc->zmode == Z_FIT_PAGE) doc->zoom = fit_page(doc->sizes, doc->rot, doc->mode, doc->cover, doc->current, g.vw, g.vh);
    else if (doc->zmode == Z_FIT_HEIGHT) doc->zoom = fit_page(doc->sizes, doc->rot, doc->mode, doc->cover, doc->current, 1 << 20, g.vh);   // (no width to fit)
}

// the width in points a reflowable document is laid out at for the view: the view's width, at most GitHub's column
// (md::MAX_WIDTH_PX, scaled by the zoom as a browser scales it), at least the engine's narrowest
float flow_width()
{
    double z = doc->zmode == Z_CUSTOM ? doc->zoom : 1;
    double col = std::min((double)g.vw, md::MAX_WIDTH_PX * z);
    return (float)std::max((double)FLOW_MIN_PT, col / (z * PX_PER_PT));
}

// the view's width changed for a reflowable document: lay it out again when it has settled
void want_flow()
{
    if (!doc->flow || !doc->opened || fabsf(flow_width() - doc->flow_w) < 0.5f) return;
    SetTimer(g.view, TIMER_REFLOW, REFLOW_DELAY, nullptr);
}

void reflow()
{
    KillTimer(g.view, TIMER_REFLOW);
    if (doc->reload) { SetTimer(g.view, TIMER_REFLOW, REFLOW_DELAY, nullptr); return; }   // (laid out once it is in)
    float w = flow_width();
    if (!doc->flow || !doc->opened || fabsf(w - doc->flow_w) < 0.5f) return;
    doc->flow_frac = doc->lay.height > 0 ? (double)doc->sy / doc->lay.height : 0;
    doc->flow_w = w;
    doc->gen = doc->eng->layout(w);
    doc->relaying = true;   // (no renders asked until its pages come)
    trace("reflow %g", w);
}

// the page under a point of the view and where on it, as fractions of the page box; false when none is
struct Anchor { int page = -1; double fx = 0, fy = 0; int vx = 0, vy = 0; bool centre = false; };
Anchor anchor_at(int vx, int vy)
{
    Anchor a;
    a.vx = vx;
    a.vy = vy;
    if (!doc->opened || doc->lay.page.empty()) return a;
    int px = doc->sx + vx, py = doc->sy + vy, best = -1;
    long best_d = 0;
    for (int i = 0; i < (int)doc->lay.page.size(); i++) {
        const Box& b = doc->lay.page[i];
        if (b.empty()) continue;
        long dy = py < b.y ? b.y - py : py > b.y + b.h ? py - (b.y + b.h) : 0;
        long dx = px < b.x ? b.x - px : px > b.x + b.w ? px - (b.x + b.w) : 0;
        long d = dx + dy;
        if (best < 0 || d < best_d) { best = i; best_d = d; }
    }
    if (best < 0) return a;
    const Box& b = doc->lay.page[best];
    a.page = best;
    a.fx = (double)(px - b.x) / b.w;
    a.fy = (double)(py - b.y) / b.h;
    return a;
}

void scrolled(bool repaint = true);

// lays the pages out again (a new zoom, mode, size or rotation), the anchor's page point kept where it was in the view (a
// centre anchor: at the view's new centre, so a resize keeps the centre)
void relayout(const Anchor& anchor)
{
    if (g.in_layout) return;
    g.in_layout = true;
    view_size();
    Anchor a = anchor;
    if (a.centre) { a.vx = g.vw / 2; a.vy = g.vh / 2; }
    if (doc->opened && a.page >= 0 && !is_continuous(doc->mode)) doc->current = a.page;
    compute_zoom();
    doc->lay = make_layout(doc->sizes, doc->rot, doc->zoom, doc->mode, doc->cover, doc->current, g.vw, g.vh, doc->flow);
    update_scrollbars();
    view_size();   // a scroll bar shown or hidden
    if (doc->zmode != Z_CUSTOM) compute_zoom();
    doc->lay = make_layout(doc->sizes, doc->rot, doc->zoom, doc->mode, doc->cover, doc->current, g.vw, g.vh, doc->flow);
    if (a.page >= 0 && a.page < (int)doc->lay.page.size() && !doc->lay.page[a.page].empty()) {
        const Box& b = doc->lay.page[a.page];
        doc->sx = b.x + (int)lround(a.fx * b.w) - a.vx;
        doc->sy = b.y + (int)lround(a.fy * b.h) - a.vy;
    }
    clamp_scroll();
    update_scrollbars();
    g.in_layout = false;
    want_flow();
    scrolled();
}

// the view moved: the current page, what to render, the page box; repaint: the whole view painted again (false: the caller
// moved the pixels and invalidated what they do not cover)
void scrolled(bool repaint)
{
    if (doc->opened && is_continuous(doc->mode)) {
        int c = current_page(doc->lay, doc->sx, doc->sy, g.vw, g.vh);
        if (c >= 0) doc->current = c;
    }
    update_page_box();
    request();
    if (repaint) InvalidateRect(g.view, nullptr, FALSE);
}

RECT autoscroll_mark_rect();

// the view's pixels moved with the pages (ScrollWindowEx, a copy on the X server; Acrobat's and mupdf's views scroll so), the
// strip uncovered painted; the autoscroll mark stays where it is, so it is painted again there and where the copy took it
void scroll_to(int x, int y)
{
    int ox = doc->sx, oy = doc->sy;
    doc->sx = x;
    doc->sy = y;
    clamp_scroll();
    update_scrollbars();
    int dx = ox - doc->sx, dy = oy - doc->sy;
    if (!fg() || !g.back || (!dx && !dy) || abs(dx) >= g.vw || abs(dy) >= g.vh) { scrolled(); return; }
    ScrollWindowEx(g.view, dx, dy, nullptr, nullptr, nullptr, nullptr, SW_INVALIDATE);
    if (g.autoscroll) {
        RECT m = autoscroll_mark_rect();
        InvalidateRect(g.view, &m, FALSE);
        OffsetRect(&m, dx, dy);
        InvalidateRect(g.view, &m, FALSE);
    }
    scrolled(false);
}

// to page p (y points down it): the page's top at the view's top
void go_page(int p, float y_pt = 0, bool history = true)
{
    if (!doc->opened || doc->pages <= 0) return;
    p = std::max(0, std::min(p, doc->pages - 1));
    if (history && p != doc->current) {
        Place here;
        here.path = doc->path;
        here.page = doc->current;
        doc->back_pages.push_back(here);
        doc->fwd_pages.clear();
    }
    doc->current = p;
    if (!is_continuous(doc->mode)) {
        Anchor none;
        relayout(none);
    }
    const Box& b = doc->lay.page[p];
    if (b.empty()) return;
    double px = 0, py = 0;
    page_to_px(0, y_pt, doc->sizes[p], doc->rot, doc->zoom, &px, &py);
    int top = y_pt > 0 && doc->rot == 0 ? b.y + (int)py : b.y - (doc->lay.flow ? 0 : PAGE_GAP / 2);
    if (!is_continuous(doc->mode)) top = y_pt > 0 && doc->rot == 0 ? (int)py : 0;
    doc->sy = top;
    clamp_scroll();
    update_scrollbars();
    if (is_continuous(doc->mode)) {
        doc->current = p;   // the page asked for, even when the next shows more of itself
        update_page_box();
        request();
        InvalidateRect(g.view, nullptr, FALSE);
    } else scrolled();
}

// the next or previous spread's first page
int step_page(int dir)
{
    int s = spread_of(doc->current, doc->mode, doc->cover) + dir;
    int n = spread_count(doc->pages, doc->mode, doc->cover);
    if (s < 0 || s >= n) return -1;
    int l, r;
    spread_pages(s, doc->pages, doc->mode, doc->cover, &l, &r);
    return l >= 0 ? l : r;
}

void next_page(int dir, bool to_bottom = false)
{
    int p = step_page(dir);
    if (p < 0) return;
    go_page(p, 0, false);
    if (to_bottom && !is_continuous(doc->mode)) scroll_to(doc->sx, doc->lay.height);
}

// a screen down or up (Space): past the end of the page in the single modes to the next one
void scroll_screen(int dir)
{
    int step = std::max(LINE, g.vh - LINE);
    if (!is_continuous(doc->mode)) {
        if (dir > 0 && doc->sy + g.vh >= doc->lay.height) { next_page(1); return; }
        if (dir < 0 && doc->sy <= 0) { next_page(-1, true); return; }
    }
    scroll_to(doc->sx, doc->sy + dir * step);
}

void scroll_lines(int dy)
{
    if (!is_continuous(doc->mode) && doc->opened) {
        if (dy > 0 && doc->sy + g.vh >= doc->lay.height) { next_page(1); return; }
        if (dy < 0 && doc->sy <= 0) { next_page(-1, true); return; }
    }
    scroll_to(doc->sx, doc->sy + dy);
}

// Page Up and Down (and mupdf's , and .): the previous or next page or spread (Acrobat's); a reflowable document has no
// pages to step through (a Markdown file is one tall page, an EPUB's chapter one): a screen up or down, as a browser's
void page_key(int dir)
{
    if (doc->lay.flow) scroll_screen(dir);
    else next_page(dir);
}

// Home and End (mupdf's g and G): the first or last page; a reflowable document's top or bottom
void go_end(int dir)
{
    if (!doc->opened) return;
    if (doc->lay.flow) scroll_to(doc->sx, dir < 0 ? 0 : doc->lay.height);
    else go_page(dir < 0 ? 0 : doc->pages - 1);
}

void set_zoom(ZoomMode m, double z, const Anchor& a)
{
    doc->zmode = m;
    if (m == Z_CUSTOM) doc->zoom = clamp_zoom(z);
    relayout(a);
    trace("zoom %d%%", (int)lround(doc->zoom * 100));
}

Anchor centre_anchor() { return anchor_at(g.vw / 2, is_continuous(doc->mode) ? 0 : g.vh / 2); }
Anchor resize_anchor() { Anchor a = anchor_at(g.vw / 2, g.vh / 2); a.centre = true; return a; }
Anchor top_anchor() { return anchor_at(g.vw / 2, 0); }

// ---- rendering ---------------------------------------------------------------------------------------------------------

// what the view needs: the parts of the pages in it that the cache lacks, then the next pages whole (the way the reader
// goes: ahead two, behind one) while the cache has room
void request()
{
    if (!fg() || !doc->opened || !doc->eng || doc->relaying) return;   // (a tab in the background renders nothing)
    std::vector<Job> jobs;
    std::vector<int> in = pages_in_view(doc->lay, doc->sx, doc->sy, g.vw, g.vh);
    size_t room = doc->cache->budget();
    for (int p : in) {
        Box part = render_part(doc->lay.page[p], doc->sx, doc->sy, g.vw, g.vh);
        if (part.empty()) continue;
        room -= std::min(room, (size_t)part.w * part.h * 4);
        if (doc->cache->covered(p, doc->rot, doc->zoom, part)) continue;
        jobs.push_back({ p, doc->rot, doc->zoom, part });
    }
    auto prefetch = [&](int p) {
        if (p < 0 || p >= doc->pages) return;
        int w, h;
        page_px(doc->sizes[p], doc->rot, doc->zoom, &w, &h);
        size_t bytes = (size_t)w * h * 4;
        if (bytes > WHOLE_TILE_MAX || bytes > room) return;
        room -= bytes;
        Box whole = { 0, 0, w, h };
        if (!doc->cache->covered(p, doc->rot, doc->zoom, whole)) jobs.push_back({ p, doc->rot, doc->zoom, whole });
    };
    int first = in.empty() ? doc->current : in.front(), last = in.empty() ? doc->current : in.back();
    // the single modes: the neighbouring spreads
    if (!is_continuous(doc->mode)) {
        int l, r, s = spread_of(doc->current, doc->mode, doc->cover);
        spread_pages(s, doc->pages, doc->mode, doc->cover, &l, &r);
        first = l >= 0 ? l : r;
        last = r >= 0 ? r : l;
    }
    for (int i = 1; i <= PREFETCH_AHEAD; i++) prefetch(last + i);
    for (int i = 1; i <= PREFETCH_BEHIND; i++) prefetch(first - i);
    doc->eng->want(jobs);
}

void make_back()
{
    if (g.back && g.bw == g.vw && g.bh == g.vh) return;
    if (g.back) DeleteObject(g.back);
    if (!g.mem) g.mem = CreateCompatibleDC(nullptr);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = g.vw;
    bi.bmiHeader.biHeight = -g.vh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* p = nullptr;
    g.back = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
    g.bits = (uint32_t*)p;
    g.bw = g.vw;
    g.bh = g.vh;
    SelectObject(g.mem, g.back);
}

void fill(int x, int y, int w, int h, uint32_t c)
{
    int x0 = std::max((int)g.clip.left, x), y0 = std::max((int)g.clip.top, y), x1 = std::min((int)g.clip.right, x + w),
        y1 = std::min((int)g.clip.bottom, y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = g.bits + (size_t)yy * g.bw;
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

// a tile into the page box (bx, by, bw x bh in the view), scaled from its zoom to the box's (nearest pixel); a stale one (a
// reflowable document's former layout) at the scale of the zoom alone, its lines where they were until the new ones come
void draw_tile(const Tile* t, int bx, int by, int bwid, int bhei, bool same_zoom, bool stale)
{
    if (t->full_w <= 0 || t->full_h <= 0) return;
    bool exact = same_zoom || (!stale && bwid == t->full_w && bhei == t->full_h);   // the box and mupdf's may differ by a pixel
    double kx = exact ? 1 : stale ? doc->zoom / t->zoom : (double)bwid / t->full_w;
    double ky = exact ? 1 : stale ? doc->zoom / t->zoom : (double)bhei / t->full_h;
    int dx0 = bx + (int)floor(t->x * kx), dy0 = by + (int)floor(t->y * ky);
    int dx1 = bx + (int)ceil((t->x + t->w) * kx), dy1 = by + (int)ceil((t->y + t->h) * ky);
    dx1 = std::min(dx1, bx + bwid);
    dy1 = std::min(dy1, by + bhei);
    int x0 = std::max((int)g.clip.left, dx0), y0 = std::max((int)g.clip.top, dy0), x1 = std::min((int)g.clip.right, dx1),
        y1 = std::min((int)g.clip.bottom, dy1);
    if (x1 <= x0 || y1 <= y0) return;
    std::vector<int> col;
    if (!exact) {
        col.resize(x1 - x0);
        for (int x = x0; x < x1; x++) col[x - x0] = std::min(t->w - 1, std::max(0, (int)((x - bx + 0.5) / kx) - t->x));
    }
    for (int y = y0; y < y1; y++) {
        int sy = exact ? y - by - t->y : std::min(t->h - 1, std::max(0, (int)((y - by + 0.5) / ky) - t->y));
        if (sy < 0 || sy >= t->h) continue;
        const uint32_t* src = &t->px[(size_t)sy * t->w];
        uint32_t* dst = g.bits + (size_t)y * g.bw;
        if (exact) {
            int sx0 = x0 - bx - t->x;
            if (sx0 < 0) continue;
            memcpy(dst + x0, src + sx0, (size_t)std::min(x1 - x0, t->w - sx0) * 4);
        } else
            for (int x = x0; x < x1; x++) dst[x] = src[col[x - x0]];
    }
}

// a hit's rectangle in the view: the page's (x, y) and its box
RECT hit_rect(int page, const RectF& r, int x, int y)
{
    double ax, ay, bx, by;
    page_to_px(r.x0, r.y0, doc->sizes[page], doc->rot, doc->zoom, &ax, &ay);
    page_to_px(r.x1, r.y1, doc->sizes[page], doc->rot, doc->zoom, &bx, &by);
    RECT o = { x + (int)floor(std::min(ax, bx)), y + (int)floor(std::min(ay, by)), x + (int)ceil(std::max(ax, bx)),
               y + (int)ceil(std::max(ay, by)) };
    return o;
}

// the search's hits on a page: each multiplied with yellow (a highlighter's: the text stays black), the one shown blended
// with the selection colour instead (mupf's colours; Acrobat 6 selected the hit shown alone)
void paint_hits(int page, int x, int y, const Box& b)
{
    auto& hits = doc->search.hits;
    auto it = std::lower_bound(hits.begin(), hits.end(), page, [](const Doc::Hit& h, int p) { return h.page < p; });
    COLORREF sel = GetSysColor(COLOR_HIGHLIGHT);
    for (; it != hits.end() && it->page == page; ++it) {
        bool current = doc->search.current == (int)(it - hits.begin());
        for (const RectF& rf : it->rects) {
            RECT r = hit_rect(page, rf, x, y);
            int x0 = std::max({ (int)g.clip.left, (int)r.left, x }), y0 = std::max({ (int)g.clip.top, (int)r.top, y });
            int x1 = std::min({ (int)g.clip.right, (int)r.right, x + b.w }), y1 = std::min({ (int)g.clip.bottom, (int)r.bottom, y + b.h });
            for (int yy = y0; yy < y1; yy++) {
                uint32_t* row = g.bits + (size_t)yy * g.bw;
                for (int xx = x0; xx < x1; xx++) {
                    uint32_t p = row[xx];
                    uint32_t r8 = p >> 16 & 0xff, g8 = p >> 8 & 0xff, b8 = p & 0xff;
                    if (current) {
                        r8 = (r8 + GetRValue(sel)) / 2;
                        g8 = (g8 + GetGValue(sel)) / 2;
                        b8 = (b8 + GetBValue(sel)) / 2;
                    } else
                        b8 = b8 * 40 / 255;   // times (255, 255, 40)
                    row[xx] = 0xff000000u | r8 << 16 | g8 << 8 | b8;
                }
            }
        }
    }
}

void paint_autoscroll_mark();

// the view's rectangle rc (the paint's): the back buffer drawn there, then copied to the window. A scroll moves what is in
// the window already (scroll_to), and the strip it uncovers is all a step paints.
void paint_view(HDC dc, const RECT& rc)
{
    make_back();
    g.clip = { std::max(0, (int)rc.left), std::max(0, (int)rc.top), std::min(g.bw, (int)rc.right), std::min(g.bh, (int)rc.bottom) };
    if (g.clip.right <= g.clip.left || g.clip.bottom <= g.clip.top) return;
    // mupdf's grey around the pages (WORKSPACE); a reflowable document white from edge to edge, as a browser shows a page
    fill(0, 0, g.bw, g.bh, doc->lay.flow ? 0xffffffff : WORKSPACE);
    std::string shown;
    if (doc->opened) {
        for (int p : pages_in_view(doc->lay, doc->sx, doc->sy, g.vw, g.vh)) {
            const Box& b = doc->lay.page[p];
            int x = b.x - doc->sx, y = b.y - doc->sy;
            // a page: white, a 1 px black frame, a 2 px shadow below and to the right (Acrobat's); a reflowable
            // document's pages are not pages: no frame, no shadow
            if (!doc->lay.flow) {
                fill(x + 2, y + b.h, b.w, 2, 0xff404040);
                fill(x + b.w, y + 2, 2, b.h, 0xff404040);
            }
            fill(x, y, b.w, b.h, 0xffffffff);
            bool exact = false;
            for (const Tile* t : doc->cache->tiles_for(p, doc->rot, doc->zoom)) {
                bool fresh = doc->cache->fresh(t), same = fresh && t->same_zoom(doc->zoom);
                draw_tile(t, x, y, b.w, b.h, same, !fresh);
                exact = exact || same;
            }
            paint_hits(p, x, y, b);
            if (!doc->lay.flow) {
                fill(x - 1, y - 1, b.w + 2, 1, 0xff000000);
                fill(x - 1, y + b.h, b.w + 2, 1, 0xff000000);
                fill(x - 1, y, 1, b.h, 0xff000000);
                fill(x + b.w, y, 1, b.h, 0xff000000);
            }
            if (exact && g.trace) {
                POINT o = { x, y };
                ClientToScreen(g.view, &o);
                char buf[96];
                snprintf(buf, sizeof buf, " %d:%d,%d,%dx%d", p + 1, (int)o.x, (int)o.y, b.w, b.h);
                shown += buf;
            }
        }
    }
    paint_autoscroll_mark();
    BitBlt(dc, g.clip.left, g.clip.top, g.clip.right - g.clip.left, g.clip.bottom - g.clip.top, g.mem, g.clip.left, g.clip.top,
           SRCCOPY);
    if (g.trace && shown != g.shown_trace) {
        g.shown_trace = shown;
        if (!shown.empty()) trace("shown%s", shown.c_str());
    }
}

// ---- the document ------------------------------------------------------------------------------------------------------

// a tab's engine has events (ctx: the tab's id); the active tab takes them at once, another when it is activated (its
// engine keeps them until then)
void engine_notify(void* ctx) { PostMessageW(g.wnd, WM_ENGINE, (WPARAM)(intptr_t)ctx, 0); }

Doc* doc_by_id(int id)
{
    for (Doc* d : g.tabs) if (d->id == id) return d;
    return nullptr;
}

// f with d the tab worked on (a tab in the background: its file written, its compiler's output)
template <class F> void with_doc(Doc* d, F f)
{
    Doc* was = doc;
    doc = d;
    f();
    doc = was;
}

void fill_toc();
void trace_toc();
bool ask_password(std::string* pw);

long long file_stamp(const std::string& path)
{
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return -1;
    return ((long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec) ^ ((long long)st.st_size << 40);
}

void unwatch_file()
{
    if (!doc->watch) return;
    if (doc->watch->fd() >= 0) sys::unwatch_fd(doc->watch->fd());
    delete doc->watch;
    doc->watch = nullptr;
    KillTimer(g.wnd, TIMER_RELOAD + doc->id);
    trace("watch off");
}

// the document's directory followed (DirWatch): an entry written, created or renamed there arms the reload timer,
// which reads the file again when its stamp changed
void watch_file()
{
    unwatch_file();
    size_t slash = doc->path.rfind('/');
    if (slash == std::string::npos) return;
    doc->watch = new shell::DirWatch;
    if (!doc->watch->watch(slash ? doc->path.substr(0, slash) : "/") || doc->watch->fd() < 0) {
        delete doc->watch;
        doc->watch = nullptr;
        trace("watch none");
        return;
    }
    sys::watch_fd(doc->watch->fd(), [](int, void* ctx) {
        Doc* d = doc_by_id((int)(intptr_t)ctx);
        if (d && d->watch && d->watch->take()) SetTimer(g.wnd, TIMER_RELOAD + d->id, RELOAD_DELAY, nullptr);
    }, (void*)(intptr_t)doc->id);
    trace("watch %s", doc->watch->dir().c_str());
}

void close_doc()
{
    if (doc->eng) doc->eng->close();
    doc->cache->clear();
    doc->opened = false;
    doc->pages = 0;
    doc->sizes.clear();
    doc->links.clear();
    doc->toc.clear();
    doc->search.needle.clear();
    doc->search.hits.clear();
    doc->search.current = -1;
    doc->search.done = true;
    fill_toc();
    doc->title.clear();
    doc->format.clear();
    doc->error.clear();
    unwatch_file();
    KillTimer(g.wnd, TIMER_RELOAD + doc->id);
    doc->reload = false;
    doc->flow = doc->relaying = false;
    doc->flow_w = 0;
    KillTimer(g.view, TIMER_REFLOW);
    if (doc->mode_before_flow >= 0) { doc->mode = (Mode)doc->mode_before_flow; doc->mode_before_flow = -1; }
    doc->current = 0;
    if (!doc->keep_history) {
        doc->back_pages.clear();
        doc->fwd_pages.clear();
    }
    doc->sx = doc->sy = 0;
    set_status(0, "");
    Anchor none;
    relayout(none);
}

void open_doc(const std::string& path, const std::string& password = std::string())
{
    close_doc();
    char* abs = realpath(path.c_str(), nullptr);
    doc->path = abs ? abs : path;
    free(abs);
    doc->password_tried = !password.empty();
    doc->password = password;
    doc->markdown = md::is_markdown(doc->path);
    doc->file_stamp = file_stamp(doc->path);
    // (a reflowable document is laid out to the view at once: the width is asked of every document, used by those)
    view_size();
    doc->gen = doc->eng->open(doc->path, password, flow_width());
    doc->cache->set_gen(doc->gen);
    set_status(0, "Opening...");
    update_title();
    trace("open %s", doc->path.c_str());
}

// the same file again (written on disk, File > Reload, the theme's font changed), the view where it was: the engine opens
// it as a new generation while the pages shown stay, drawn from the cache's tiles (stale: never covering a need, so the new
// document's replace them as they come); nothing is asked of the engine until it is in (relaying). The page, the scroll
// position and the zoom are kept (OPENED: restore), the history, the outline's expansion when it is the same, the search.
void reload_doc()
{
    if (doc->path.empty()) return;
    if (!doc->opened) { open_doc(doc->path, doc->password); return; }   // (nothing shown: an open)
    KillTimer(g.wnd, TIMER_RELOAD + doc->id);
    doc->restore = true;
    doc->restore_at = { doc->path, doc->current, doc->sx, doc->sy };
    doc->restore_anchor.clear();
    doc->reload = true;
    doc->file_stamp = file_stamp(doc->path);
    KillTimer(g.view, TIMER_REFLOW);
    view_size();
    doc->gen = doc->eng->open(doc->path, doc->password, flow_width());
    doc->cache->set_gen(doc->gen);
    doc->relaying = true;
    trace("reload %s", doc->path.c_str());
}

// another document from the history or a link, the history kept; to the place once it is open
void stop_compile();

void open_place(const Place& p, const std::string& anchor = std::string())
{
    if (!doc->source.empty() && p.path != doc->comp_out) stop_compile();
    doc->restore = true;
    doc->restore_at = p;
    doc->restore_anchor = anchor;
    doc->keep_history = true;
    open_doc(p.path);
    doc->keep_history = false;
}

// ---- a typesetting source: its compiler's PDF -------------------------------------------------------------------------

// the compiler's diagnostics in the pane under the pages ("": the pane hidden)
void show_errors(const std::string& text)
{
    doc->errors_text = text;
    if (!g.errors || !fg()) return;
    std::string t;
    for (char c : text) { if (c == '\n') t += '\r'; t += c; }   // (the edit's line ends)
    bool want = !text.empty();
    if (want) SetWindowTextW(g.errors, WS(t));
    if (g.errors_on != want) {
        g.errors_on = want;
        layout_chrome();
    }
}

void stop_compile()
{
    if (doc->comp.fd() >= 0) sys::unwatch_fd(doc->comp.fd());
    if (doc->comp.running()) trace("compiler stopped");
    doc->comp.stop();
    doc->source.clear();
    doc->comp_out.clear();
    doc->comp_status.clear();
    show_errors("");
}

// the compiler said something: a compile done opens its PDF (again, the view kept); a failed one shows its diagnostics,
// the last good PDF staying
void on_compiler()
{
    int fd = doc->comp.fd();
    std::vector<Compiler::Result> rs = doc->comp.take();
    if (doc->comp.fd() < 0 && fd >= 0) sys::unwatch_fd(fd);   // (it ended: take closed the pipe)
    std::string prog = Compiler::program(doc->comp.kind());
    for (const Compiler::Result& r : rs) {
        switch (r.what) {
        case Compiler::Result::COMPILED: {
            trace("compiled %s", r.summary.c_str());
            show_errors("");
            doc->comp_status = prog + ": " + r.summary;
            set_status(0, doc->comp_status);
            if (doc->path != doc->comp_out || (!doc->opened && !doc->reload)) open_doc(doc->comp_out);
            else if (file_stamp(doc->comp_out) != doc->file_stamp) reload_doc();
            break;
        }
        case Compiler::Result::FAILED:
            trace("compile failed %s", r.summary.c_str());
            show_errors(r.text);
            doc->comp_status = prog + ": " + r.summary + (doc->opened ? " (the last good document is shown)" : "");
            set_status(0, doc->comp_status);
            break;
        case Compiler::Result::ENDED:
            trace("compiler ended %s", r.summary.c_str());
            if (!r.text.empty()) show_errors(r.text);
            doc->comp_status = prog + " " + r.summary;
            set_status(0, doc->comp_status);
            break;
        }
    }
}

// FILE.typ, FILE.tex: shown as the PDF their compiler makes of them (typst watch, latexmk -pvc: compile.h), into
// mupf-PID-N in mupf's state directory (N the tab's id); true when path is such a source (shown or, without its compiler, said so)
bool open_source(const std::string& path)
{
    Compiler::Kind k = Compiler::kind_of(path);
    if (k == Compiler::NONE) return false;
    stop_compile();
    close_doc();
    char* abs = realpath(path.c_str(), nullptr);
    doc->source = abs ? abs : path;
    free(abs);
    doc->path.clear();
    char st[4096];
    std::string parent = lhde_state_dir(st, sizeof st) ? st : "/tmp";
    Compiler::sweep(parent, "mupf-");
    std::string dir = parent + "/mupf-" + std::to_string((long)getpid()) + "-" + std::to_string(doc->id);   // (a tab's own)
    std::string err;
    if (!doc->comp.start(k, doc->source, dir, &err)) {
        doc->comp_status = "Cannot show " + base_of(doc->source) + ": " + err;
        set_status(0, doc->comp_status);
        trace("compile none %s", err.c_str());
        update_title();
        return true;
    }
    char* real = realpath(dir.c_str(), nullptr);
    doc->comp_out = (real ? std::string(real) : dir) + "/" + base_of(doc->comp.output());
    free(real);
    sys::watch_fd(doc->comp.fd(), [](int, void* ctx) {
        Doc* d = doc_by_id((int)(intptr_t)ctx);
        if (d) with_doc(d, on_compiler);
    }, (void*)(intptr_t)doc->id);
    doc->comp_status = std::string(Compiler::program(k)) + ": compiling...";
    set_status(0, doc->comp_status);
    trace("compile %s %s", Compiler::program(k), doc->comp_out.c_str());
    update_title();
    return true;
}

// a file to show (the command line, File > Open, a drop): a source through its compiler, anything else as it is
void open_file(const std::string& path)
{
    if (open_source(path)) return;
    stop_compile();
    open_doc(path);
}

// to a place: in this document at once, another one opened
void go_place(const Place& p)
{
    if (p.path != doc->path) { open_place(p); return; }
    if (p.sy >= 0) scroll_to(p.sx, p.sy);
    else go_page(p.page, 0, false);
}

// where the view is, for the history: a page in this document; in another one also the scroll position
Place here_place(bool position)
{
    Place p;
    p.path = doc->path;
    p.page = doc->current;
    if (position) { p.sx = doc->sx; p.sy = doc->sy; }
    return p;
}

void take_hits(const Event& e);
void start_search(const std::string& needle);

// a reflowable document laid out again at the view's new width: its pages and outline anew, the view at the same fraction
// of it; the tiles of the former layout drawn until the new ones come; the search done again
void relaid(Event& e)
{
    doc->relaying = false;
    doc->cache->set_gen(doc->gen);
    doc->pages = e.pages;
    doc->sizes = e.sizes;
    // the same entries (a Markdown file's headings): the tree as it is, expanded as it was; their places are new
    bool same = e.toc.size() == doc->toc.size();
    for (size_t i = 0; same && i < e.toc.size(); i++) same = e.toc[i].title == doc->toc[i].title && e.toc[i].level == doc->toc[i].level;
    doc->toc = std::move(e.toc);
    doc->flow_w = e.flow_w;
    doc->links.clear();
    if (!same) fill_toc();
    doc->current = std::min(doc->current, doc->pages - 1);
    Anchor none;
    relayout(none);
    doc->sy = (int)lround(doc->flow_frac * doc->lay.height);
    clamp_scroll();
    update_scrollbars();
    scrolled();
    trace("relaid %d pages %g", doc->pages, doc->flow_w);
    if (!doc->search.needle.empty()) start_search(doc->search.needle);
}

void share_cache();

void on_engine()
{
    Event e;
    bool sizes_changed = false, reload = false;
    while (doc->eng->take(e)) {
        if (e.gen != doc->gen) { delete e.tile; continue; }
        switch (e.kind) {
        case Event::OPENED:
            if (e.relaid) { relaid(e); break; }
            reload = doc->reload;
            doc->reload = doc->relaying = false;
            doc->reload_tries = 0;
            doc->opened = true;
            doc->pages = e.pages;
            doc->sizes = e.sizes;
            doc->title = e.title;
            doc->format = e.format;
            if (reload) {   // the same entries: the tree as it is, expanded as it was
                bool same = e.toc.size() == doc->toc.size();
                for (size_t i = 0; same && i < e.toc.size(); i++) same = e.toc[i].title == doc->toc[i].title && e.toc[i].level == doc->toc[i].level;
                doc->toc = std::move(e.toc);
                if (!same) fill_toc();
                doc->links.clear();   // (the stale tiles stay behind until the new renders replace them)
            } else {
                doc->toc = std::move(e.toc);
                fill_toc();
            }
            doc->markdown = e.markdown;
            doc->flow = e.reflowable;
            doc->flow_w = e.flow_w;
            if (doc->flow) {   // a column of text: continuous and upright, the page layout chosen kept for the next PDF
                if (doc->mode != MODE_CONTINUOUS && doc->mode_before_flow < 0) doc->mode_before_flow = doc->mode;
                doc->mode = MODE_CONTINUOUS;
                doc->rot = 0;
            }
            // a reload: at the page it was on (a Single Page layout lays that page out alone)
            doc->current = reload ? std::max(0, std::min(doc->restore_at.page, doc->pages - 1)) : 0;
            doc->sx = doc->sy = 0;
            set_status(0, doc->source.empty() ? "" : doc->comp_status);
            trace("opened %d pages %s", doc->pages, doc->format.c_str());
            for (size_t i = 0; g.trace && i < doc->toc.size(); i++)   // the outline: where each entry goes, in points
                trace("tocentry %zu %d %d %g %s", i, doc->toc[i].level, doc->toc[i].page + 1, doc->toc[i].y, doc->toc[i].title.c_str());
            update_title();
            {
                Anchor none;
                relayout(none);
                scroll_to((doc->lay.width - g.vw) / 2, 0);   // a page wider than the view: its middle (mupdf centres it)
            }
            if (doc->flow) trace("flow %g", doc->flow_w);   // laid out to the view: this many points wide
            if (!doc->watch && doc->source.empty()) watch_file();   // (a compiler's PDF: opened again when it says so)
            if (doc->restore) {
                doc->restore = false;
                std::string anchor = doc->restore_anchor;
                doc->restore_anchor.clear();
                int entry = -1;
                for (size_t i = 0; !anchor.empty() && i < doc->toc.size(); i++)
                    if (md::slug(doc->toc[i].title) == anchor) { entry = (int)i; break; }
                if (entry >= 0) {
                    doc->toc_at = entry;
                    go_page(doc->toc[(size_t)entry].page, doc->toc[(size_t)entry].y, false);
                } else if (doc->restore_at.sy >= 0) scroll_to(doc->restore_at.sx, doc->restore_at.sy);
                else if (doc->restore_at.page > 0) go_page(doc->restore_at.page, 0, false);
                trace("restored %d,%d page %d", doc->sx, doc->sy, doc->current + 1);
            }
            if (reload && !doc->search.needle.empty()) {   // the hits found again, the view left where it is
                start_search(doc->search.needle);
                doc->search.shown_first = true;
            }
            break;
        case Event::FAILED: {
            if (doc->reload) {   // the file caught half written, or broken now: the pages as they were, tried again
                trace("reload failed %s", e.error.c_str());
                if (++doc->reload_tries <= RELOAD_TRIES) SetTimer(g.wnd, TIMER_RELOAD + doc->id, RELOAD_RETRY, nullptr);
                else {
                    doc->reload = false;   // (relaying stays: the next write opens it again)
                    doc->reload_tries = 0;
                    set_status(0, "The document could not be read again: " + e.error);
                }
                break;
            }
            doc->error = e.error;
            set_status(0, "");
            update_title();
            trace("failed %s", e.error.c_str());
            if (e.password) {   // asked for, as Acrobat does, again after a wrong one; Cancel leaves the window empty
                std::string pw;
                if (ask_password(&pw)) open_doc(doc->path, pw);
                break;
            }
            std::string msg = "There was an error opening this document. " + e.error;
            shell::message_box(g.wnd, "mupf", msg, MB_OK | MB_ICONEXCLAMATION);
            break;
        }
        case Event::SIZES:
            for (size_t i = 0; i < e.sizes.size() && e.first + i < doc->sizes.size(); i++) {
                SizeF& s = doc->sizes[e.first + i];
                if (s.w != e.sizes[i].w || s.h != e.sizes[i].h) { s = e.sizes[i]; sizes_changed = true; }
            }
            break;
        case Event::RENDERED:
            trace("rendered %d %dx%d of %dx%d at %d%%", e.page + 1, e.tile->w, e.tile->h, e.tile->full_w, e.tile->full_h,
                  (int)lround(e.tile->zoom * 100));
            doc->cache->put(e.tile, doc->current, doc->zoom);
            e.tile = nullptr;
            if (g.tabs.size() > 1) share_cache();
            InvalidateRect(g.view, nullptr, FALSE);
            break;
        case Event::HITS: case Event::SEARCH_DONE:
            take_hits(e);
            break;
        case Event::LINKS:
            for (const Link& l : e.links)   // a page's links: their rectangles in points and where they go
                trace("linkrect %d %g %g %g %g %s", e.page + 1, l.rect.x0, l.rect.y0, l.rect.x1, l.rect.y1,
                      l.page >= 0 ? ("page " + std::to_string(l.page + 1)).c_str() : l.uri.c_str());
            doc->links[e.page] = std::move(e.links);
            break;
        default:
            break;
        }
    }
    if (sizes_changed) relayout(top_anchor());
}

// ---- the search --------------------------------------------------------------------------------------------------------

void search_status()
{
    auto& s = doc->search;
    char b[128];
    int n = (int)s.hits.size();
    if (s.needle.empty()) b[0] = 0;
    else if (!s.done && n == 0) snprintf(b, sizeof b, "Searching... page %d of %d", std::min(s.searched + 1, doc->pages), doc->pages);
    else if (!s.done) snprintf(b, sizeof b, "Searching... match %d of %d", s.current + 1, n);
    else if (n == 0) snprintf(b, sizeof b, "No matches were found.");
    else snprintf(b, sizeof b, "Match %d of %d", s.current + 1, n);
    set_status(0, b);
}

// to hit i: its page, scrolled so its first line is in view (a third down the view when it was not)
void show_hit(int i)
{
    auto& s = doc->search;
    if (i < 0 || i >= (int)s.hits.size()) return;
    s.current = i;
    const Doc::Hit& h = s.hits[i];
    if (!is_continuous(doc->mode) && h.page != doc->current) go_page(h.page, 0, false);
    const Box& b = doc->lay.page[h.page];
    if (!b.empty() && !h.rects.empty()) {
        RECT r = hit_rect(h.page, h.rects[0], b.x, b.y);   // in the plane
        int x = doc->sx, y = doc->sy;
        if (r.top < doc->sy || r.bottom > doc->sy + g.vh) y = r.top - g.vh / 3;
        if (r.left < doc->sx || r.right > doc->sx + g.vw) x = r.left - g.vw / 3;
        if (is_continuous(doc->mode)) {
            doc->sx = x;
            doc->sy = y;
            clamp_scroll();
            update_scrollbars();
            doc->current = h.page;   // the hit's page, even when the next shows more of itself
            update_page_box();
            request();
            InvalidateRect(g.view, nullptr, FALSE);
        } else scroll_to(x, y);
    }
    InvalidateRect(g.view, nullptr, FALSE);
    search_status();
    trace("match %d of %zu page %d", i + 1, s.hits.size(), h.page + 1);
}

void start_search(const std::string& needle)
{
    auto& s = doc->search;
    s.needle = needle;
    s.hits.clear();
    s.current = -1;
    s.searched = 0;
    s.shown_first = false;
    s.done = needle.empty() || !doc->opened;
    if (doc->opened) s.id = doc->eng->search(needle, doc->current);
    trace("search %s", needle.c_str());
    search_status();
    InvalidateRect(g.view, nullptr, FALSE);
}

// the Find box shown and focused, its text selected: the header's search box (it may hide behind its magnifier) or the
// toolbar's
void focus_find()
{
    if (g.header_find) { shell::lhheader::open_search(); return; }
    if (!g.find_edit) return;
    if (!g.show_toolbar) { g.show_toolbar = true; layout_chrome(); }
    SetFocus(g.find_edit);
    SendMessageW(g.find_edit, EM_SETSEL, 0, -1);
}

std::string find_text()
{
    HWND box = g.header_find ? shell::lhheader::search_box() : g.find_edit;
    return box ? WuxWindowText(box) : "";
}

// F3, Shift+F3, Return in the box: the next or previous hit; a new word in the box searches for it
void find(int dir)
{
    std::string text = find_text();
    if (text.empty()) { focus_find(); return; }
    auto& s = doc->search;
    if (text != s.needle) { start_search(text); return; }
    int n = (int)s.hits.size();
    if (n == 0) {
        if (s.done) MessageBeep(MB_OK);
        return;
    }
    show_hit(((s.current < 0 ? (dir > 0 ? -1 : 0) : s.current) + dir + n) % n);
}

// a page's hits from the engine: in page order among the others; the first to come (the first after the current page) shown
void take_hits(const Event& e)
{
    auto& s = doc->search;
    if (e.search != s.id) return;
    s.searched = e.searched;
    if (e.kind == Event::SEARCH_DONE) {
        s.done = true;
        trace("search done %zu", s.hits.size());
        search_status();
        return;
    }
    std::vector<Doc::Hit> add;
    for (size_t i = 0; i < e.hits.size(); i++) {
        int k = i < e.hit_of.size() ? e.hit_of[i] : 0;
        if (add.empty() || add.back().index != k) {
            Doc::Hit h;
            h.page = e.page;
            h.index = k;
            add.push_back(h);
        }
        add.back().rects.push_back(e.hits[i]);
    }
    auto at = std::lower_bound(s.hits.begin(), s.hits.end(), e.page, [](const Doc::Hit& h, int p) { return h.page < p; });
    int pos = (int)(at - s.hits.begin());
    s.hits.insert(at, add.begin(), add.end());
    if (s.current >= pos) s.current += (int)add.size();
    if (!s.shown_first && !add.empty()) {
        s.shown_first = true;
        show_hit(pos);
    } else {
        search_status();
        InvalidateRect(g.view, nullptr, FALSE);
    }
}

Doc* open_tab(const std::string& path, bool show);

// File > Open (Ctrl+O) into the active tab; Open in New Tab (Ctrl+T, the tab bar's new tab button) into a new one, shown
// (the active tab when it has no document)
void open_dialog(bool new_tab)
{
    WCHAR file[4096] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g.wnd;
    ofn.lpstrFilter = L"All Documents (*.pdf, *.xps, *.oxps, *.epub, *.cbz, *.fb2, *.mobi, *.md, *.typ, *.tex)\0*.pdf;*.xps;*.oxps;*.epub;*.cbz;*.fb2;*.mobi;*.md;*.markdown;*.mkd;*.typ;*.tex\0"
                      L"Adobe PDF Files (*.pdf)\0*.pdf\0XPS Documents (*.xps, *.oxps)\0*.xps;*.oxps\0"
                      L"Markdown Files (*.md, *.markdown, *.mkd)\0*.md;*.markdown;*.mkd\0"
                      L"Typst and LaTeX Sources (*.typ, *.tex)\0*.typ;*.tex\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof file / sizeof file[0];
    ofn.lpstrTitle = L"Open";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    if (new_tab && (doc->opened || !doc->path.empty() || !doc->source.empty())) open_tab(WuxUtf8(file), true);
    else open_file(WuxUtf8(file));
}

// ---- the window --------------------------------------------------------------------------------------------------------

// a protected document's password (IDD_PASSWORD): true with the text typed on OK
INT_PTR CALLBACK password_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        std::string t = "'" + base_of(doc->path) + "' is protected. Please enter a Document Open Password.";
        SetDlgItemTextW(dlg, IDC_PASSWORD_TEXT, WS(t));
        SetDlgItemTextW(dlg, IDC_PASSWORD_NOTE, doc->password_tried ? L"The password is not right. Please try again." : L"");
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        SetFocus(GetDlgItem(dlg, IDC_PASSWORD));
        trace("password asked%s", doc->password_tried ? " again" : "");
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            *(std::string*)GetWindowLongPtrW(dlg, DWLP_USER) = WuxWindowText(GetDlgItem(dlg, IDC_PASSWORD));
            EndDialog(dlg, 1);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, 0); return TRUE; }
        break;
    }
    return FALSE;
}

bool ask_password(std::string* pw)
{
    return DialogBoxParamW(g.res, MAKEINTRESOURCEW(IDD_PASSWORD), g.wnd, password_proc, (LPARAM)pw) == 1;
}

INT_PTR CALLBACK goto_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM)
{
    switch (msg) {
    case WM_INITDIALOG: {
        char b[32];
        snprintf(b, sizeof b, "%d", doc->current + 1);
        SetDlgItemTextW(dlg, IDC_GOTO_PAGE, WS(b));
        snprintf(b, sizeof b, "of %d", doc->pages);
        SetDlgItemTextW(dlg, IDC_GOTO_OF, WS(b));
        SendDlgItemMessageW(dlg, IDC_GOTO_PAGE, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(dlg, IDC_GOTO_PAGE));
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            int n = (int)GetDlgItemInt(dlg, IDC_GOTO_PAGE, nullptr, FALSE);
            if (n < 1 || n > doc->pages) {
                char b[96];
                snprintf(b, sizeof b, "There is no page numbered %d in this document.", n);
                shell::message_box(dlg, "Go To Page", b, MB_OK | MB_ICONEXCLAMATION);
                return TRUE;
            }
            EndDialog(dlg, n);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, 0); return TRUE; }
        break;
    }
    return FALSE;
}

INT_PTR CALLBACK about_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM)
{
    switch (msg) {
    case WM_INITDIALOG:
        SendDlgItemMessageW(dlg, IDC_ABOUT_ICON, STM_SETICON, (WPARAM)LoadIconW(nullptr, (LPCWSTR)IDI_INFORMATION), 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) EndDialog(dlg, LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}

void set_fullscreen(bool on)
{
    if (on == g.fullscreen) return;
    if (on) save_state();
    g.fullscreen = on;
    if (!g.rebar) SetMenu(g.wnd, on ? nullptr : g.menu);   // (under the header the menu is the band's)
    FlxpSetFullscreen(g.wnd, on);
    layout_chrome();
    SetFocus(g.view);
}

void update_menu()
{
    if (!fg()) return;
    HMENU m = g.menu;
    auto check = [&](UINT id, bool on) { CheckMenuItem(m, id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED)); };
    auto enable = [&](UINT id, bool on) { EnableMenuItem(m, id, MF_BYCOMMAND | (on ? MF_ENABLED : MF_GRAYED)); };
    check(CMD_TOOLBAR, g.show_toolbar);
    check(CMD_STATUSBAR, g.show_status);
    check(CMD_CONTENTS, g.show_toc);
    check(CMD_LARGE_HEADER, g.large_header);
    enable(CMD_LARGE_HEADER, g.header != nullptr);   // (the XP themes have no header)
    CheckMenuRadioItem(m, CMD_SINGLE, CMD_CONT_FACING, CMD_SINGLE + doc->mode, MF_BYCOMMAND);
    check(CMD_COVER, doc->cover);
    enable(CMD_COVER, is_facing(doc->mode) && !doc->flow);
    for (UINT id : { CMD_SINGLE, CMD_CONTINUOUS, CMD_FACING, CMD_CONT_FACING }) enable(id, !doc->flow);   // (a column of text)
    check(CMD_FIT_PAGE, doc->zmode == Z_FIT_PAGE);
    check(CMD_FIT_WIDTH, doc->zmode == Z_FIT_WIDTH);
    check(CMD_FULLSCREEN, g.fullscreen);
    bool d = doc->opened;
    for (UINT id : { CMD_CLOSE, CMD_RELOAD, CMD_PROPERTIES, CMD_FIRST, CMD_LAST, CMD_GOTO, CMD_ZOOM_IN, CMD_ZOOM_OUT, CMD_ACTUAL,
                     CMD_FIT_PAGE, CMD_FIT_WIDTH, CMD_ROT_CW, CMD_ROT_CCW })
        enable(id, d);
    enable(CMD_LOCATE, d && !doc->toc.empty());
    enable(CMD_ROT_CW, d && !doc->flow);
    enable(CMD_ROT_CCW, d && !doc->flow);
    enable(CMD_PREV, d && step_page(-1) >= 0);
    enable(CMD_NEXT, d && step_page(1) >= 0);
    enable(CMD_BACK, d && !doc->back_pages.empty());
    enable(CMD_FORWARD, d && !doc->fwd_pages.empty());
}

void update_toolbar()
{
    if (!g.toolbar || !fg()) return;
    auto en = [](int id, bool on) { SendMessageW(g.toolbar, TB_ENABLEBUTTON, id, MAKELONG(on, 0)); };
    bool d = doc->opened;
    for (int id : { CMD_ZOOM_IN, CMD_ZOOM_OUT, CMD_ACTUAL, CMD_FIT_PAGE, CMD_FIT_WIDTH }) en(id, d);
    if (bar_drawn()) InvalidateRect(g.toolbar, nullptr, TRUE);   // band_checked
    else {
        SendMessageW(g.toolbar, TB_CHECKBUTTON, CMD_FIT_PAGE, MAKELONG(doc->zmode == Z_FIT_PAGE, 0));
        SendMessageW(g.toolbar, TB_CHECKBUTTON, CMD_FIT_WIDTH, MAKELONG(doc->zmode == Z_FIT_WIDTH, 0));
    }
    if (g.status) InvalidateRect(g.status, nullptr, FALSE);   // the page part's arrows, enabled or not
    if (g.header) shell::lhheader::set_history(d && !doc->back_pages.empty(), d && !doc->fwd_pages.empty());
}

void set_mode(Mode m)
{
    Anchor a = top_anchor();
    doc->mode = m;
    relayout(a);
    if (!is_continuous(m)) go_page(doc->current, 0, false);
    trace("layout %d", (int)m);
}

void rotate(int by)
{
    Anchor a = top_anchor();
    doc->rot = (doc->rot + by + 360) % 360;
    relayout(a);
    trace("rotation %d", doc->rot);
}

// ---- the tabs ----------------------------------------------------------------------------------------------------------
// Several documents in one window, a tab each (IE7's and Firefox's tabs on XP): each its own engine thread, layout, render
// cache, scroll position, history, search and Contents tree; the window's title, the header's crumbs, the status bar and
// the pane are the active tab's. The rendered pages kept are the window's budget (CACHE_BUDGET) across the tabs: a tab in
// the background renders nothing, and its pages are the first dropped when the active one needs the room.

void autoscroll_stop();
void on_engine();

// a tab's label: its document's name (as the window's title), "New Tab" for one without a document (Firefox's name)
std::string tab_label(const Doc* d)
{
    if (!d->source.empty()) return base_of(d->source);
    if (d->markdown && !d->title.empty()) return d->title;
    if (!d->path.empty()) return base_of(d->path);
    return "New Tab";
}

// a new tab (not yet shown), its layout and zoom those of the tab it is opened from (the first: mupf.ini's)
Doc* new_doc(const Doc* like)
{
    Doc* d = new Doc;
    d->id = g.next_id++;
    if (like) {
        d->mode = like->mode_before_flow >= 0 ? (Mode)like->mode_before_flow : like->mode;
        d->cover = like->cover;
        d->zmode = like->zmode;
        d->zoom = like->zoom;
    }
    return d;
}

// its windows and threads, once the window is there: the Contents tree (hidden until it is the active tab's), the engine,
// the cache
void init_doc(Doc* d)
{
    d->tree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, nullptr,
                              WS_CHILD | WS_TABSTOP | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
                              0, 0, 10, 10, g.wnd, (HMENU)(INT_PTR)ID_TREE, nullptr, nullptr);
    if (g.font) SendMessageW(d->tree, WM_SETFONT, (WPARAM)g.font, FALSE);
    d->cache = new Cache(CACHE_BUDGET);
    d->eng = new Engine(engine_notify, (void*)(intptr_t)d->id);
    if (!g.md_font.family.empty() || !g.md_font.file[0].empty()) d->eng->set_font(g.md_font);
}

// the window's budget over the tabs: past it the other tabs' pages go first, the least recently shown first
void share_cache()
{
    size_t total = 0;
    for (Doc* d : g.tabs) total += d->cache ? d->cache->bytes() : 0;
    if (total <= (size_t)CACHE_BUDGET) return;
    std::vector<Doc*> by_age(g.tabs);
    std::sort(by_age.begin(), by_age.end(), [](const Doc* a, const Doc* b) { return a->shown_at < b->shown_at; });
    for (Doc* d : by_age) {
        if (total <= (size_t)CACHE_BUDGET) break;
        if (d == g.active || !d->cache || !d->cache->bytes()) continue;
        size_t before = d->cache->bytes(), over = total - CACHE_BUDGET;
        d->cache->set_budget(before > over ? before - over : 0);
        d->cache->trim(d->current, d->zoom);
        d->cache->set_budget(CACHE_BUDGET);
        total -= before - d->cache->bytes();
        trace("tab %d pages dropped %zu bytes", tab_index(d) + 1, before - d->cache->bytes());
    }
}

void show_errors(const std::string& text);

// d shown: its pane, its errors, its place in the view (laid out again for the view's size, which may have changed while
// it was in the background), its title, crumbs and status; what its engine sent meanwhile taken
void activate(Doc* d)
{
    if (!d || d == g.active) return;
    Doc* old = g.active;
    if (old) {
        if (g.autoscroll) autoscroll_stop();
        g.panning = false;
        if (old->eng) old->eng->want({});   // (its renders stop; its pages stay until the room is needed)
        if (old->tree && GetFocus() == old->tree) SetFocus(g.view);
    }
    g.active = doc = d;
    d->shown_at = ++g.shown_clock;
    g.crumbs_for.clear();
    g.count = 0;
    show_errors(d->errors_text);
    layout_chrome();
    Anchor a = resize_anchor();
    relayout(a);
    set_status(0, d->message);
    update_title();
    update_page_box();
    on_engine();
    update_toolbar();
    InvalidateRect(g.view, nullptr, FALSE);
    trace("tab %d of %zu %s", tab_index(d) + 1, g.tabs.size(), tab_label(d).c_str());
}

// a new tab after the active one, shown or left in the background, path opened in it ("": an empty tab)
Doc* open_tab(const std::string& path, bool show)
{
    Doc* d = new_doc(g.active);
    init_doc(d);
    g.tabs.insert(g.tabs.begin() + (g.active ? tab_index(g.active) + 1 : (int)g.tabs.size()), d);
    if (show) {
        activate(d);
        if (!path.empty()) open_file(path);
    } else if (!path.empty()) {
        with_doc(d, [&] {
            view_size();
            open_file(path);
        });
    }
    tabs_changed();
    layout_chrome();   // (the tab bar shows with a second tab)
    return d;
}

// a tab closed (Ctrl+W, its close button, a middle click): its compiler stopped, its watch ended, its engine and thread
// gone; the next tab to the right shown (else the one to the left). The last tab is not closed: its document is (File >
// Close), the window staying.
void close_tab(Doc* d)
{
    if (!d) return;
    if (g.tabs.size() <= 1) {
        with_doc(d, [] {
            stop_compile();
            close_doc();
            doc->path.clear();
            update_title();
        });
        return;
    }
    int at = tab_index(d);
    if (d == g.active) activate(g.tabs[(size_t)(at + 1 < (int)g.tabs.size() ? at + 1 : at - 1)]);
    with_doc(d, [] {
        stop_compile();
        unwatch_file();
        KillTimer(g.wnd, TIMER_RELOAD + doc->id);
    });
    delete d->eng;   // (ends its thread)
    delete d->cache;
    if (d->tree) DestroyWindow(d->tree);
    g.tabs.erase(g.tabs.begin() + at);
    trace("tab closed %d, %zu left", at + 1, g.tabs.size());
    if (d->icon) DestroyIcon(d->icon);
    delete d;
    tabs_changed();
    layout_chrome();
    update_title();
}

// Ctrl+Tab, Ctrl+Shift+Tab (and Ctrl+Page Down, Page Up): the next or previous tab, round
void cycle_tab(int dir)
{
    int n = (int)g.tabs.size();
    if (n < 2) return;
    activate(g.tabs[(size_t)((tab_index(g.active) + dir + n) % n)]);
}

// ---- the tab bar -------------------------------------------------------------------------------------------------------
// A row of the tabs across the window under the toolbar (the XP themes) or under the menu band (the Longhorn header), with
// the new tab button after the last tab; hidden with one tab (IE7's), unless flxp.ini's mupf_tabs = always. Two looks,
// measured against lhde's Firefox looks (share/firefox/userChrome.css.in), so that mupf's tabs and Firefox's look alike:
//   XP, Firefox 4's on XP (the xp section): a 26-row BTNFACE row; the tabs from x 2, overlapping by a pixel, Firefox 4's
//     100 to 250 px wide; the selected tab 24 rows from row 2 over the line under the others (joined to what is below), the
//     others 21 rows from row 4; drawn as the style's Tab.TABITEM (normal, hot, selected; the selected one's lower edge
//     left out), the line its side edge's colour; classic, Windows' tab control in the 3D colours. Text 6 px from the left.
//   Longhorn, Firefox's Longhorn navigation (the longhorn and lhopaque sections): 23-row tabs from x 0, 200 px at most,
//     square-shouldered (2 px corners), a dark outer edge (black at 36%) and a light inner one, a glossy fill lighter in
//     its upper half (translucent white over the row), the selected one near white; dark grey text (#45403d); under them
//     the 2 rows of the line the content starts below (white at 40%, then BTNSHADOW). The row is the caption's colour
//     (ACTIVECAPTION), as Firefox's Longhorn look gives its tab row when its menu bar lies between it and the glass.
// The close button (on the active tab, IE7's), its glyph and the new tab button's "+" are mupf's drawings (Firefox's
// pictures are not lhde's to copy); a middle click on a tab closes it, a double click on the empty row opens a new one.
const int TAB_ID = 20;
struct TabBox { RECT r = {}; RECT close = {}; };
struct {
    HWND wnd = nullptr;
    std::vector<TabBox> boxes;      // the tabs' rectangles, in g.tabs' order
    RECT newtab = {};
    int hot = -1;                   // the tab under the pointer (-1 none); NEW_HOT the new tab button
    bool hot_close = false;
    int pressed_close = -1;         // the tab whose close button is held down
    bool pressed_new = false;
    HTHEME theme = nullptr;         // the style's Tab (the XP look)
    std::string traced;
} tbar;
const int NEW_HOT = 1000;
void command(int id);

bool tabs_always() { return shell::setting("mupf_tabs", "") == "always"; }
bool tabbar_shown() { return (g.tabs.size() > 1 || tabs_always()) && !g.fullscreen; }
bool tabbar_longhorn() { return g.header != nullptr; }
int tabbar_height() { return tabbar_longhorn() ? 25 : 26; }

// the tabs' places for the bar's width w
void tab_layout(int w)
{
    bool lh = tabbar_longhorn();
    int n = (int)g.tabs.size();
    int x0 = lh ? 0 : 2, newtab_w = lh ? 24 : 28, max_w = lh ? 200 : 250, min_w = 100;
    int room = std::max(0, w - x0 - newtab_w - 4);
    int tw = n ? std::max(min_w, std::min(max_w, (room + n - 1) / n)) : max_w;
    if (n && tw * n - (n - 1) > room) tw = std::max(40, (room + n - 1) / n);
    tbar.boxes.assign((size_t)n, TabBox());
    int x = x0;
    for (int i = 0; i < n; i++) {
        bool sel = g.tabs[(size_t)i] == g.active;
        RECT r = lh ? RECT{ x, 0, x + tw, 23 } : sel ? RECT{ x, 2, x + tw, 26 } : RECT{ x, 4, x + tw, 25 };
        tbar.boxes[(size_t)i].r = r;
        if (sel) {   // the close button: 16 px, 3 px from the tab's right edge, in the middle of its text's rows
            int cy = lh ? 11 : 14;
            tbar.boxes[(size_t)i].close = { r.right - 3 - 16, cy - 8, r.right - 3, cy + 8 };
        }
        x += tw - 1;   // (the next tab overlaps its edge)
    }
    x += 3;
    tbar.newtab = lh ? RECT{ x, 2, x + newtab_w - 2, 21 } : RECT{ x, 4, x + newtab_w, 25 };
}

// over a 32 bpp DIB's pixels: a rectangle of colour c (0xRRGGBB) at alpha a, clipped to the bitmap
struct Pixels {
    uint32_t* px;
    int w, h;
    void blend(int x0, int y0, int x1, int y1, uint32_t c, double a)
    {
        x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(w, x1); y1 = std::min(h, y1);
        int r = c >> 16 & 255, gr = c >> 8 & 255, b = c & 255;
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                uint32_t& p = px[(size_t)y * w + x];
                int pr = p >> 16 & 255, pg = p >> 8 & 255, pb = p & 255;
                pr += (int)lround((r - pr) * a); pg += (int)lround((gr - pg) * a); pb += (int)lround((b - pb) * a);
                p = 0xff000000u | (uint32_t)pr << 16 | (uint32_t)pg << 8 | (uint32_t)pb;
            }
    }
    uint32_t at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h ? px[(size_t)y * w + x] & 0xffffff : 0; }
};

// a vertical gradient of colour c from alpha a0 to a1 over rows y0..y1
void gradient(Pixels& p, int x0, int y0, int x1, int y1, uint32_t c0, double a0, uint32_t c1, double a1)
{
    for (int y = y0; y < y1; y++) {
        double t = y1 - y0 > 1 ? (double)(y - y0) / (y1 - y0 - 1) : 0;
        int r = (int)lround((c0 >> 16 & 255) * (1 - t) + (c1 >> 16 & 255) * t);
        int gr = (int)lround((c0 >> 8 & 255) * (1 - t) + (c1 >> 8 & 255) * t);
        int b = (int)lround((c0 & 255) * (1 - t) + (c1 & 255) * t);
        p.blend(x0, y, x1, y + 1, (uint32_t)r << 16 | (uint32_t)gr << 8 | (uint32_t)b, a0 * (1 - t) + a1 * t);
    }
}

// the Longhorn tab: the concept's glossy tab (the longhorn section's .tab-background)
void paint_lh_tab(Pixels& p, const RECT& r, bool sel, bool hot)
{
    int x0 = r.left, x1 = r.right, y0 = r.top, y1 = r.bottom, mid = (y0 + y1) / 2;
    if (sel) {
        gradient(p, x0 + 1, y0 + 1, x1 - 1, mid, 0xfbf9f7, .97, 0xf4f0ed, .95);
        gradient(p, x0 + 1, mid, x1 - 1, y1, 0xe0dbd7, .95, 0xd8d3d0, .95);
    } else if (hot) {
        gradient(p, x0 + 1, y0 + 1, x1 - 1, mid, 0xffffff, .55, 0xffffff, .40);
        gradient(p, x0 + 1, mid, x1 - 1, y1, 0xffffff, .24, 0xffffff, .16);
    } else {
        gradient(p, x0 + 1, y0 + 1, x1 - 1, mid, 0xffffff, .34, 0xffffff, .22);
        gradient(p, x0 + 1, mid, x1 - 1, y1, 0xffffff, .06, 0x000000, .02);
    }
    // the light inner edge (left and top; the right one fainter), the dark outer one with 2 px corners, no lower edge
    p.blend(x0 + 1, y0 + 1, x1 - 1, y0 + 2, 0xffffff, sel ? 1 : .55);
    p.blend(x0 + 1, y0 + 2, x0 + 2, y1, 0xffffff, sel ? 1 : .55);
    p.blend(x1 - 2, y0 + 2, x1 - 1, y1, 0xffffff, sel ? .6 : .3);
    p.blend(x0 + 2, y0, x1 - 2, y0 + 1, 0x000000, .36);
    p.blend(x0, y0 + 2, x0 + 1, y1, 0x000000, .36);
    p.blend(x1 - 1, y0 + 2, x1, y1, 0x000000, .36);
    p.blend(x0 + 1, y0 + 1, x0 + 2, y0 + 2, 0x000000, .36);
    p.blend(x1 - 2, y0 + 1, x1 - 1, y0 + 2, 0x000000, .36);
}

// the XP tab: the style's Tab.TABITEM, or classic Windows' tab control's raised edges
void paint_xp_tab(HDC dc, const RECT& r, bool sel, bool hot)
{
    if (tbar.theme) {
        RECT d = r;
        if (sel) d.bottom += 6;   // (the selected tab's lower edge falls below the bar: joined to what is under it)
        DrawThemeBackground(tbar.theme, dc, TABP_TABITEM, sel ? TIS_SELECTED : hot ? TIS_HOT : TIS_NORMAL, &d, &r);
        return;
    }
    FillRect(dc, &r, GetSysColorBrush(COLOR_3DFACE));
    HPEN light = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DHILIGHT)), dark = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DDKSHADOW)),
         shadow = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DSHADOW));
    HGDIOBJ o = SelectObject(dc, light);
    MoveToEx(dc, r.left, r.bottom, nullptr); LineTo(dc, r.left, r.top + 2); LineTo(dc, r.left + 2, r.top); LineTo(dc, r.right - 2, r.top);
    SelectObject(dc, dark);
    MoveToEx(dc, r.right - 2, r.top + 1, nullptr); LineTo(dc, r.right - 1, r.top + 2); LineTo(dc, r.right - 1, r.bottom);
    SelectObject(dc, shadow);
    MoveToEx(dc, r.right - 2, r.top + 2, nullptr); LineTo(dc, r.right - 2, r.bottom);
    SelectObject(dc, o);
    DeleteObject(light); DeleteObject(dark); DeleteObject(shadow);
}

// the close button's cross (8 x 8, two pixels thick) in a 16 px box; hot: on a red square, white (mupf's drawing)
void paint_close(HDC dc, const RECT& b, bool hot, bool down)
{
    COLORREF ink = RGB(90, 90, 90);
    if (hot || down) {
        HBRUSH red = CreateSolidBrush(down ? RGB(160, 40, 30) : RGB(200, 60, 45));
        RECT f = { b.left + 1, b.top + 1, b.right - 1, b.bottom - 1 };
        FillRect(dc, &f, red);
        DeleteObject(red);
        ink = RGB(255, 255, 255);
    }
    HPEN pen = CreatePen(PS_SOLID, 1, ink);
    HGDIOBJ o = SelectObject(dc, pen);
    int cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
    for (int d = -1; d <= 0; d++) {
        MoveToEx(dc, cx - 4 + d + 1, cy - 4, nullptr); LineTo(dc, cx + 4 + d + 1, cy + 4);
        MoveToEx(dc, cx + 3 + d + 1, cy - 4, nullptr); LineTo(dc, cx - 5 + d + 1, cy + 4);
    }
    SelectObject(dc, o);
    DeleteObject(pen);
}

void trace_tabbar()
{
    if (!g.trace || !tbar.wnd || !IsWindowVisible(tbar.wnd)) return;
    std::string s;
    char b[96];
    for (size_t i = 0; i < tbar.boxes.size() && i < g.tabs.size(); i++) {
        POINT c = { (tbar.boxes[i].r.left + tbar.boxes[i].r.right) / 2, (tbar.boxes[i].r.top + tbar.boxes[i].r.bottom) / 2 };
        ClientToScreen(tbar.wnd, &c);
        snprintf(b, sizeof b, "%s%zu %d,%d%s", s.empty() ? "" : " | ", i + 1, (int)c.x, (int)c.y, g.tabs[i] == g.active ? " active" : "");
        s += b;
        s += " " + tab_label(g.tabs[i]);
        if (g.tabs[i] == g.active) {
            POINT x = { (tbar.boxes[i].close.left + tbar.boxes[i].close.right) / 2, (tbar.boxes[i].close.top + tbar.boxes[i].close.bottom) / 2 };
            ClientToScreen(tbar.wnd, &x);
            snprintf(b, sizeof b, " close %d,%d", (int)x.x, (int)x.y);
            s += b;
        }
    }
    POINT nt = { (tbar.newtab.left + tbar.newtab.right) / 2, (tbar.newtab.top + tbar.newtab.bottom) / 2 };
    ClientToScreen(tbar.wnd, &nt);
    snprintf(b, sizeof b, " | new %d,%d", (int)nt.x, (int)nt.y);
    s += b;
    if (s != tbar.traced) { tbar.traced = s; trace("tabs %s", s.c_str()); }
}

void paint_tabbar(HDC wdc)
{
    RECT rc;
    GetClientRect(tbar.wnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;
    tab_layout(w);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bm) return;
    HDC dc = CreateCompatibleDC(wdc);
    HGDIOBJ obm = SelectObject(dc, bm);
    Pixels p = { (uint32_t*)bits, w, h };
    bool lh = tabbar_longhorn();
    if (lh) {
        HBRUSH cb = CreateSolidBrush(GetSysColor(COLOR_ACTIVECAPTION));
        FillRect(dc, &rc, cb);
        DeleteObject(cb);
    }
    else FillRect(dc, &rc, GetSysColorBrush(COLOR_3DFACE));
    if (!lh && !tbar.theme && IsThemeActive()) tbar.theme = OpenThemeData(tbar.wnd, L"Tab");
    int sel = -1;
    // the tabs behind the selected one, left to right; the selected one last, over its neighbours' edges
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < tbar.boxes.size(); i++) {
            bool s = g.tabs[i] == g.active;
            if (s != (pass == 1)) continue;
            if (s) sel = (int)i;
            const RECT& r = tbar.boxes[i].r;
            if (lh) paint_lh_tab(p, r, s, tbar.hot == (int)i);
            else {
                if (s && !tbar.theme) {   // classic: the line the selected tab stands on, under the others
                    RECT line = { 0, h - 1, w, h };
                    FillRect(dc, &line, GetSysColorBrush(COLOR_3DHILIGHT));
                }
                paint_xp_tab(dc, r, s, tbar.hot == (int)i);
            }
        }
    if (!lh && tbar.theme && sel >= 0) {
        // the line under the tabs: the selected tab's side edge colour (as lhde-firefox's xp-tab-line), the tab over it
        const RECT& r = tbar.boxes[(size_t)sel].r;
        uint32_t edge = p.at(r.left, (r.top + r.bottom) / 2);
        p.blend(0, h - 1, r.left, h, edge, 1);
        p.blend(r.right, h - 1, w, h, edge, 1);
    }
    if (lh) {   // the line the content starts below: white at 40%, then the shadow
        p.blend(0, h - 2, w, h - 1, 0xffffff, .4);
        COLORREF sh = GetSysColor(COLOR_3DSHADOW);
        p.blend(0, h - 1, w, h, (uint32_t)GetRValue(sh) << 16 | (uint32_t)GetGValue(sh) << 8 | GetBValue(sh), 1);
        if (tbar.hot == NEW_HOT) p.blend(tbar.newtab.left, tbar.newtab.top, tbar.newtab.right, tbar.newtab.bottom, 0xffffff, tbar.pressed_new ? .2 : .35);
    } else if (tbar.theme) {
        DrawThemeBackground(tbar.theme, dc, TABP_TABITEM, tbar.hot == NEW_HOT ? TIS_HOT : TIS_NORMAL, &tbar.newtab, nullptr);
    } else paint_xp_tab(dc, tbar.newtab, false, false);
    // the new tab button's "+" (mupf's), 9 px across
    {
        HPEN pen = CreatePen(PS_SOLID, 1, lh ? RGB(0x45, 0x40, 0x3d) : GetSysColor(COLOR_BTNTEXT));
        HGDIOBJ o = SelectObject(dc, pen);
        int cx = (tbar.newtab.left + tbar.newtab.right) / 2, cy = (tbar.newtab.top + tbar.newtab.bottom) / 2 + (lh ? 0 : 1);
        for (int d = 0; d < 2; d++) {
            MoveToEx(dc, cx - 4, cy - 1 + d, nullptr); LineTo(dc, cx + 5, cy - 1 + d);
            MoveToEx(dc, cx - 1 + d, cy - 5, nullptr); LineTo(dc, cx - 1 + d, cy + 4);
        }
        SelectObject(dc, o);
        DeleteObject(pen);
    }
    // the labels: the file's icon (16 px), the name to the close button or the edge
    HGDIOBJ of = SelectObject(dc, g.font ? (HGDIOBJ)g.font : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    for (size_t i = 0; i < tbar.boxes.size(); i++) {
        Doc* d = g.tabs[i];
        bool s = d == g.active;
        const RECT& r = tbar.boxes[i].r;
        int dy = !lh && !s ? 1 : 0;   // (an unselected XP tab's text a row lower: Firefox's padding-top 2 on a tab 3 rows shorter)
        int top = lh ? r.top : r.top + (s ? 0 : -2), bottom = lh ? r.bottom : r.top + (s ? 24 : 22);
        int x = r.left + 6;
        std::string key = d->source.empty() ? d->path : d->source;
        if (!key.empty()) {
            if (d->icon_for != key) {
                if (d->icon) DestroyIcon(d->icon);
                d->icon = shell::icon_for(key, 16);
                d->icon_for = key;
            }
            if (d->icon) DrawIconEx(dc, x, (top + bottom) / 2 - 8 + dy, d->icon, 16, 16, 0, nullptr, DI_NORMAL);
            x += 16 + (lh ? 5 : 3);
        }
        RECT t = { x, top + dy, (s ? tbar.boxes[i].close.left : r.right) - 3, bottom + dy };
        SetTextColor(dc, lh ? RGB(0x45, 0x40, 0x3d) : GetSysColor(COLOR_BTNTEXT));
        std::u16string label = W(tab_label(d));
        DrawTextW(dc, (LPCWSTR)label.c_str(), (int)label.size(), &t, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (s) paint_close(dc, tbar.boxes[i].close, tbar.hot == (int)i && tbar.hot_close, tbar.pressed_close == (int)i);
    }
    SelectObject(dc, of);
    BitBlt(wdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, obm);
    DeleteDC(dc);
    DeleteObject(bm);
    trace_tabbar();
}

// what is at (x, y) of the bar: a tab (its index; *close on its close button), NEW_HOT, or -1
int tab_hit(POINT pt, bool* close)
{
    *close = false;
    if (PtInRect(&tbar.newtab, pt)) return NEW_HOT;
    // the selected tab first (it lies over its neighbours' edges)
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < tbar.boxes.size() && i < g.tabs.size(); i++) {
            if ((g.tabs[i] == g.active) != (pass == 0)) continue;
            RECT r = tbar.boxes[i].r;
            r.bottom = std::max(r.bottom, (LONG)tabbar_height());
            if (!PtInRect(&r, pt)) continue;
            *close = g.tabs[i] == g.active && PtInRect(&tbar.boxes[i].close, pt);
            return (int)i;
        }
    return -1;
}

LRESULT CALLBACK tabbar_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
    bool close = false;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        paint_tabbar(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int hit = tab_hit(pt, &close);
        if (hit != tbar.hot || close != tbar.hot_close) {
            tbar.hot = hit;
            tbar.hot_close = close;
            InvalidateRect(h, nullptr, FALSE);
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (tbar.hot != -1) { tbar.hot = -1; tbar.hot_close = false; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        int hit = tab_hit(pt, &close);
        if (hit == NEW_HOT) { tbar.pressed_new = true; SetCapture(h); }
        else if (hit >= 0 && close) { tbar.pressed_close = hit; SetCapture(h); }
        else if (hit >= 0) { activate(g.tabs[(size_t)hit]); SetFocus(g.view); }   // (on the press, as IE7's and Firefox's)
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        int hit = tab_hit(pt, &close);
        bool was_new = tbar.pressed_new;
        int was_close = tbar.pressed_close;
        tbar.pressed_new = false;
        tbar.pressed_close = -1;
        if (GetCapture() == h) ReleaseCapture();
        InvalidateRect(h, nullptr, FALSE);
        if (was_new && hit == NEW_HOT) { trace("tabbar new"); command(CMD_NEW_TAB); }
        else if (was_close >= 0 && hit == was_close && close && (size_t)hit < g.tabs.size()) {
            trace("tabbar close %d", hit + 1);
            close_tab(g.tabs[(size_t)hit]);
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK:   // the empty row: a new tab (Firefox's)
        if (tab_hit(pt, &close) == -1) command(CMD_NEW_TAB);
        return 0;
    case WM_MBUTTONUP: {     // a middle click closes a tab (IE7's and Firefox's)
        int hit = tab_hit(pt, &close);
        if (hit >= 0 && hit != NEW_HOT && (size_t)hit < g.tabs.size()) close_tab(g.tabs[(size_t)hit]);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (tbar.pressed_new || tbar.pressed_close >= 0) { tbar.pressed_new = false; tbar.pressed_close = -1; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_THEMECHANGED:
        if (tbar.theme) { CloseThemeData(tbar.theme); tbar.theme = nullptr; }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void make_tabbar()
{
    WNDCLASSW tc = {};
    tc.lpfnWndProc = tabbar_proc;
    tc.style = CS_DBLCLKS;
    tc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    tc.lpszClassName = L"mupf_tabs";
    RegisterClassW(&tc);
    tbar.wnd = CreateWindowExW(0, L"mupf_tabs", nullptr, WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 10, 10, g.wnd, (HMENU)(INT_PTR)TAB_ID,
                             nullptr, nullptr);
}

// the tabs or their labels changed: the bar drawn again (shown or hidden: layout_chrome)
void tabs_changed()
{
    if (!tbar.wnd) return;
    if (tabbar_shown() != (IsWindowVisible(tbar.wnd) != FALSE)) layout_chrome();
    InvalidateRect(tbar.wnd, nullptr, FALSE);
}

void locate_toc();

void command(int id)
{
    switch (id) {
    case CMD_OPEN: open_dialog(false); break;
    case CMD_NEW_TAB: open_dialog(true); break;
    case CMD_NEXT_TAB: cycle_tab(1); break;
    case CMD_PREV_TAB: cycle_tab(-1); break;
    case CMD_CLOSE: close_tab(g.active); break;
    case CMD_PROPERTIES:
        if (doc->opened) shell::properties(g.wnd, { doc->source.empty() ? doc->path : doc->source });
        break;
    case CMD_EXIT: PostMessageW(g.wnd, WM_CLOSE, 0, 0); break;
    case CMD_RELOAD: reload_doc(); break;
    case CMD_TOOLBAR: g.show_toolbar = !g.show_toolbar; layout_chrome(); break;
    case CMD_STATUSBAR: g.show_status = !g.show_status; layout_chrome(); break;
    case CMD_LARGE_HEADER:
        g.large_header = !g.large_header;
        if (g.header) {
            configure_header();
            shell::lhheader::refit(g.wnd, layout_chrome);
            RedrawWindow(g.wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
        }
        trace("large header %s", g.large_header ? "on" : "off");
        break;
    case CMD_CONTENTS:
        g.show_toc = !g.show_toc;
        trace("contents %s", g.show_toc ? "shown" : "hidden");
        layout_chrome();
        // the keys stay with the pages: the tree takes the focus when it is clicked (or tabbed to), not when it is shown
        if (!g.show_toc && GetFocus() == doc->tree) SetFocus(g.view);
        break;
    case CMD_LOCATE: locate_toc(); break;
    case CMD_ZOOM_IN: if (doc->opened) set_zoom(Z_CUSTOM, zoom_in(doc->zoom), centre_anchor()); break;
    case CMD_ZOOM_OUT: if (doc->opened) set_zoom(Z_CUSTOM, zoom_out(doc->zoom), centre_anchor()); break;
    case CMD_ACTUAL: if (doc->opened) set_zoom(Z_CUSTOM, 1.0, centre_anchor()); break;
    case CMD_FIT_PAGE: if (doc->opened) { set_zoom(Z_FIT_PAGE, 0, top_anchor()); go_page(doc->current, 0, false); } break;
    case CMD_FIT_WIDTH: if (doc->opened) set_zoom(Z_FIT_WIDTH, 0, top_anchor()); break;
    case CMD_SINGLE: case CMD_CONTINUOUS: case CMD_FACING: case CMD_CONT_FACING:
        if (!doc->flow) set_mode((Mode)(id - CMD_SINGLE));
        break;
    case CMD_COVER: if (!doc->flow) { doc->cover = !doc->cover; set_mode(doc->mode); } break;
    case CMD_ROT_CW: if (doc->opened && !doc->flow) rotate(90); break;
    case CMD_ROT_CCW: if (doc->opened && !doc->flow) rotate(-90); break;
    case CMD_FULLSCREEN: set_fullscreen(!g.fullscreen); break;
    case CMD_FIRST: go_page(0); break;
    case CMD_LAST: go_page(doc->pages - 1); break;
    case CMD_PREV: next_page(-1); break;
    case CMD_NEXT: next_page(1); break;
    case CMD_GOTO:
        if (doc->opened) {
            int n = (int)DialogBoxParamW(g.res, MAKEINTRESOURCEW(IDD_GOTO), g.wnd, goto_proc, 0);
            if (n > 0) go_page(n - 1);
        }
        break;
    case CMD_BACK:
        if (!doc->back_pages.empty()) {
            Place p = doc->back_pages.back();
            doc->back_pages.pop_back();
            doc->fwd_pages.push_back(here_place(p.path != doc->path));
            go_place(p);
        }
        break;
    case CMD_FORWARD:
        if (!doc->fwd_pages.empty()) {
            Place p = doc->fwd_pages.back();
            doc->fwd_pages.pop_back();
            doc->back_pages.push_back(here_place(p.path != doc->path));
            go_place(p);
        }
        break;
    case CMD_FIND: focus_find(); break;
    case CMD_FIND_NEXT: find(1); break;
    case CMD_FIND_PREV: find(-1); break;
    case CMD_ABOUT: DialogBoxParamW(g.res, MAKEINTRESOURCEW(IDD_ABOUT), g.wnd, about_proc, 0); break;
    }
    update_toolbar();
}

// ---- the toolbar -------------------------------------------------------------------------------------------------------

enum { GL_PREV, GL_NEXT, GL_PREV_OFF, GL_NEXT_OFF, GL_ZOOMOUT, GL_ZOOMIN, GL_ACTUAL, GL_FITPAGE, GL_FITWIDTH, GL_CONTENTS, GL_FIND,
       GL_LOCATE, GL_SINGLE, GL_CONTINUOUS, GL_FACING, GL_CONT_FACING, GL_COVER, GL_COUNT };
// each glyph's greyed copy (a disabled button's) follows the strip: GL_COUNT + i
inline int greyed(int i) { return GL_COUNT + i; }

// the glyphs: plain shapes in XP's toolbar colours on a key colour (mupf's own drawing, 16 x 16)
void draw_glyph(HDC dc, int i, int ox)
{
    auto pen = [&](COLORREF c, int w) { return SelectObject(dc, CreatePen(PS_SOLID, w, c)); };
    auto brush = [&](COLORREF c) { return SelectObject(dc, CreateSolidBrush(c)); };
    auto done = [&](HGDIOBJ op, HGDIOBJ ob) { DeleteObject(SelectObject(dc, op)); if (ob) DeleteObject(SelectObject(dc, ob)); };
    const COLORREF blue = RGB(33, 93, 214), dark = RGB(10, 50, 140), white = RGB(255, 255, 255), grey = RGB(90, 90, 90);
    HGDIOBJ op, ob;
    auto page = [&](int x0, int y0, int x1, int y1) {
        HGDIOBJ p1 = pen(grey, 1), b1 = brush(white);
        Rectangle(dc, ox + x0, y0, ox + x1, y1);
        done(p1, b1);
    };
    auto magnifier = [&](int sign) {
        HGDIOBJ p1 = pen(RGB(200, 140, 30), 3);
        MoveToEx(dc, ox + 3, 13, nullptr); LineTo(dc, ox + 7, 9);
        done(p1, nullptr);
        p1 = pen(dark, 1);
        HGDIOBJ b1 = brush(RGB(220, 235, 255));
        Ellipse(dc, ox + 5, 1, ox + 15, 11);
        done(p1, b1);
        if (sign) {
            p1 = pen(blue, 1);
            MoveToEx(dc, ox + 7, 6, nullptr); LineTo(dc, ox + 13, 6);
            if (sign > 0) { MoveToEx(dc, ox + 10, 3, nullptr); LineTo(dc, ox + 10, 9); }
            done(p1, nullptr);
        }
    };
    switch (i) {
    case GL_PREV: case GL_NEXT: case GL_PREV_OFF: case GL_NEXT_OFF: {
        bool off = i == GL_PREV_OFF || i == GL_NEXT_OFF;
        op = pen(off ? RGB(150, 150, 150) : dark, 1); ob = brush(off ? RGB(190, 190, 190) : blue);
        Ellipse(dc, ox + 0, 0, ox + 16, 16);
        done(op, ob);
        op = pen(white, 1); ob = brush(white);
        if (i == GL_PREV || i == GL_PREV_OFF) { POINT t[3] = { { ox + 10, 4 }, { ox + 10, 11 }, { ox + 5, 7 } }; Polygon(dc, t, 3); }
        else { POINT t[3] = { { ox + 6, 4 }, { ox + 6, 11 }, { ox + 11, 7 } }; Polygon(dc, t, 3); }
        done(op, ob);
        break;
    }
    case GL_ZOOMOUT: magnifier(-1); break;
    case GL_ZOOMIN: magnifier(1); break;
    case GL_FIND: magnifier(0); break;
    case GL_ACTUAL: {
        page(3, 0, 13, 16);
        HFONT f = CreateFontW(-9, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Tahoma");
        HGDIOBJ of = SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, blue);
        RECT r = { ox + 3, 1, ox + 13, 15 };
        DrawTextW(dc, L"1", 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DeleteObject(SelectObject(dc, of));
        break;
    }
    case GL_FITPAGE:
        page(4, 2, 12, 14);
        op = pen(blue, 1); ob = nullptr;
        MoveToEx(dc, ox + 0, 3, nullptr); LineTo(dc, ox + 0, 0); LineTo(dc, ox + 4, 0);
        MoveToEx(dc, ox + 12, 0, nullptr); LineTo(dc, ox + 15, 0); LineTo(dc, ox + 15, 4);
        MoveToEx(dc, ox + 0, 12, nullptr); LineTo(dc, ox + 0, 15); LineTo(dc, ox + 4, 15);
        MoveToEx(dc, ox + 12, 15, nullptr); LineTo(dc, ox + 15, 15); LineTo(dc, ox + 15, 11);
        done(op, ob);
        break;
    case GL_FITWIDTH: {
        page(2, 0, 14, 16);
        op = pen(blue, 1); ob = brush(blue);
        MoveToEx(dc, ox + 3, 8, nullptr); LineTo(dc, ox + 13, 8);
        POINT l[3] = { { ox + 3, 8 }, { ox + 6, 5 }, { ox + 6, 11 } };
        POINT r[3] = { { ox + 12, 8 }, { ox + 9, 5 }, { ox + 9, 11 } };
        Polygon(dc, l, 3); Polygon(dc, r, 3);
        done(op, ob);
        break;
    }
    case GL_CONTENTS:
        page(0, 0, 16, 16);
        op = pen(grey, 1); ob = nullptr;
        MoveToEx(dc, ox + 3, 3, nullptr); LineTo(dc, ox + 3, 12); LineTo(dc, ox + 6, 12);
        MoveToEx(dc, ox + 3, 7, nullptr); LineTo(dc, ox + 6, 7);
        done(op, ob);
        op = pen(blue, 1); ob = brush(blue);
        Rectangle(dc, ox + 2, 2, ox + 5, 5);
        Rectangle(dc, ox + 7, 6, ox + 13, 8);
        Rectangle(dc, ox + 7, 11, ox + 13, 13);
        done(op, ob);
        break;
    // Locate in Contents: a tree's lines and rows, the deepest row in the selection's blue
    case GL_LOCATE:
        op = pen(grey, 1); ob = nullptr;
        MoveToEx(dc, ox + 2, 2, nullptr); LineTo(dc, ox + 2, 13); LineTo(dc, ox + 5, 13);
        MoveToEx(dc, ox + 2, 7, nullptr); LineTo(dc, ox + 5, 7);
        MoveToEx(dc, ox + 7, 9, nullptr); LineTo(dc, ox + 7, 13); LineTo(dc, ox + 9, 13);
        done(op, ob);
        op = pen(grey, 1); ob = brush(grey);
        Rectangle(dc, ox + 1, 0, ox + 4, 3);
        Rectangle(dc, ox + 6, 6, ox + 13, 8);
        done(op, ob);
        op = pen(dark, 1); ob = brush(blue);
        Rectangle(dc, ox + 9, 11, ox + 16, 16);
        done(op, ob);
        break;
    // the page layouts (Acrobat 6's four and the cover page, as small pages): one page; pages in a column; two side by
    // side; two by two; a pair under a page alone on the right
    case GL_SINGLE: page(4, 1, 12, 15); break;
    case GL_CONTINUOUS: page(4, 0, 12, 7); page(4, 9, 12, 16); break;
    case GL_FACING: page(1, 2, 9, 14); page(8, 2, 16, 14); break;
    case GL_CONT_FACING: page(1, 0, 9, 7); page(8, 0, 16, 7); page(1, 9, 9, 16); page(8, 9, 16, 16); break;
    case GL_COVER: page(8, 0, 16, 7); page(1, 9, 9, 16); page(8, 9, 16, 16); break;
    }
    if (i >= GL_SINGLE && i <= GL_COVER) {   // a line of text on each page, in the toolbar's blue
        op = pen(blue, 1); ob = nullptr;
        auto line = [&](int x0, int x1, int y) { MoveToEx(dc, ox + x0, y, nullptr); LineTo(dc, ox + x1, y); };
        switch (i) {
        case GL_SINGLE: line(6, 10, 4); line(6, 10, 7); line(6, 10, 10); break;
        case GL_CONTINUOUS: line(6, 10, 3); line(6, 10, 12); break;
        case GL_FACING: line(3, 7, 6); line(3, 7, 9); line(10, 14, 6); line(10, 14, 9); break;
        case GL_CONT_FACING: line(3, 7, 3); line(10, 14, 3); line(3, 7, 12); line(10, 14, 12); break;
        case GL_COVER: line(10, 14, 3); line(3, 7, 12); line(10, 14, 12); break;
        }
        done(op, ob);
    }
}

// the strip drawn on magenta, made a 32 bpp image with alpha (magenta transparent, the rest opaque), and after it the same
// greyed (a disabled button's: the grey of each pixel's luminance, lightened, as the toolbar's disabled images)
HIMAGELIST make_glyphs()
{
    HIMAGELIST il = ImageList_Create(16, 16, ILC_COLOR32, 2 * GL_COUNT, 0);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 2 * GL_COUNT * 16;
    bi.bmiHeader.biHeight = -16;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP strip = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ old = SelectObject(dc, strip);
    HBRUSH key = CreateSolidBrush(RGB(255, 0, 255));
    RECT r = { 0, 0, 2 * GL_COUNT * 16, 16 };
    FillRect(dc, &r, key);
    DeleteObject(key);
    for (int i = 0; i < GL_COUNT; i++) draw_glyph(dc, i, i * 16);
    SelectObject(dc, old);
    DeleteDC(dc);
    uint32_t* px = (uint32_t*)bits;
    const int W = 2 * GL_COUNT * 16, half = GL_COUNT * 16;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < half; x++) {
            uint32_t& p = px[y * W + x];
            if ((p & 0xffffff) == 0xff00ff) { p = 0; px[y * W + half + x] = 0; continue; }
            p |= 0xff000000u;
            int lum = ((p >> 16 & 255) * 30 + (p >> 8 & 255) * 59 + (p & 255) * 11) / 100;
            uint32_t gr = (uint32_t)(128 + lum / 2);
            px[y * W + half + x] = 0xff000000u | gr << 16 | gr << 8 | gr;
        }
    ImageList_Add(il, strip, nullptr);
    DeleteObject(strip);
    return il;
}

const char* tip_for(int id)
{
    switch (id) {
    case CMD_ZOOM_OUT: return "Zoom Out";
    case CMD_ZOOM_IN: return "Zoom In";
    case CMD_ACTUAL: return "Actual Size";
    case CMD_FIT_PAGE: return "Fit Page";
    case CMD_FIT_WIDTH: return "Fit Width";
    case CMD_FIND_NEXT: return "Find Next";
    }
    return "";
}

WNDPROC edit_base = nullptr;

// the page box: Return goes to the page typed; the find box: Return finds (Shift+Return backwards), the box keeping the
// focus for the next; Escape back to the pages
LRESULT CALLBACK edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_RETURN && h == g.find_edit) {
        find(GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
        update_toolbar();
        return 0;
    }
    if (msg == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_ESCAPE)) {
        if (wp == VK_RETURN && h == g.page_edit) {
            int n = atoi(WuxWindowText(h).c_str());
            SetFocus(g.view);   // (the edit hides: WM_KILLFOCUS)
            if (n >= 1 && n <= doc->pages) go_page(n - 1);
            else update_page_box();
            update_toolbar();
        } else {
            SetFocus(g.view);
            update_page_box();
        }
        return 0;
    }
    if (msg == WM_CHAR && (wp == '\r' || wp == 27)) return 0;   // no beep
    if (msg == WM_KILLFOCUS && h == g.page_edit) {
        ShowWindow(h, SW_HIDE);   // the page part's text again
        InvalidateRect(g.status, nullptr, FALSE);
    }
    return CallWindowProcW(edit_base, h, msg, wp, lp);
}

// the toolbar (mupf's taste: Zoom Out, Zoom In | Actual Size, Fit Page, Fit Width | the find box and Find Next, as Acrobat 6
// had its Find box in the toolbar; the pages are the status bar's (page_nav); under the Longhorn header the header's search box is the
// Find box, and the toolbar ends with Fit Width). Under the XP themes a toolbar of its own at the
// top (CCS_NOMOVEY: it stays where layout_chrome puts it); under the Longhorn header a band on the menu band's row, as the
// Explorer's 4051 command bar (flxp/explorer/explorer.cpp, lhtool): a flat list toolbar in the rebar, no gripper, its band
// header 30 px (4051's gap from Help to the first button), on the folder type's gradient (lhbar) with its frames.
void make_toolbar(bool band)
{
    DWORD style = WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_NODIVIDER;
    style |= band ? WS_CLIPSIBLINGS | TBSTYLE_LIST | TBSTYLE_TRANSPARENT | CCS_NORESIZE | CCS_NOPARENTALIGN : CCS_NOMOVEY;
    g.toolbar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr, style, 0, 0, 0, 0, band ? g.rebar : g.wnd,
                                (HMENU)(INT_PTR)ID_TOOLBAR, nullptr, nullptr);
    if (band && lhbar::enabled()) SetWindowTheme(g.toolbar, L"", L"");   // drawn by lhbar on the gradient
    SendMessageW(g.toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    if (band) {
        SendMessageW(g.toolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS | TBSTYLE_EX_DRAWDDARROWS | TBSTYLE_EX_HIDECLIPPEDBUTTONS);
        SendMessageW(g.toolbar, TB_SETMAXTEXTROWS, 1, 0);
        SendMessageW(g.toolbar, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), FALSE);
        SendMessageW(g.toolbar, TB_SETBITMAPSIZE, 0, MAKELONG(16, 16));
    }
    if (!g.glyphs) g.glyphs = make_glyphs();
    SendMessageW(g.toolbar, TB_SETIMAGELIST, 0, (LPARAM)g.glyphs);
    const BYTE E = TBSTATE_ENABLED;
    const BYTE CHECK = band && lhbar::enabled() ? BTNS_BUTTON : BTNS_CHECK;
    TBBUTTON b[] = {
        { GL_ZOOMOUT, CMD_ZOOM_OUT, E, BTNS_BUTTON, {0}, 0, -1 },
        { GL_ZOOMIN, CMD_ZOOM_IN, E, BTNS_BUTTON, {0}, 0, -1 },
        { 8, 0, 0, BTNS_SEP, {0}, 0, -1 },
        { GL_ACTUAL, CMD_ACTUAL, E, BTNS_BUTTON, {0}, 0, -1 },
        { GL_FITPAGE, CMD_FIT_PAGE, E, CHECK, {0}, 0, -1 },
        { GL_FITWIDTH, CMD_FIT_WIDTH, E, CHECK, {0}, 0, -1 },
        { 8, 0, 0, BTNS_SEP, {0}, 0, -1 },
        { 150, ID_FIND_EDIT, 0, BTNS_SEP, {0}, 0, -1 },   // the find box goes over this
        { GL_FIND, CMD_FIND_NEXT, E, BTNS_BUTTON, {0}, 0, -1 },
    };
    // the header's search box is the Find box: the toolbar ends with Fit Width
    const int n = (int)(sizeof b / sizeof b[0]) - (band && g.header_find ? 3 : 0);
    // on the bar the gaps are disabled empty buttons, as the Explorer's (a flat separator would draw its etch)
    if (band) for (TBBUTTON& t : b) if (t.fsStyle == BTNS_SEP && !t.idCommand) { t.dwData = t.iBitmap; t.iBitmap = I_IMAGENONE; t.fsStyle = BTNS_BUTTON; }
    SendMessageW(g.toolbar, TB_ADDBUTTONSW, n, (LPARAM)b);
    if (band)
        for (int i = 0; i < n; i++) {
            if (b[i].iBitmap != I_IMAGENONE) continue;
            TBBUTTONINFOW bi = {};
            bi.cbSize = sizeof bi; bi.dwMask = TBIF_BYINDEX | TBIF_SIZE; bi.cx = (WORD)b[i].dwData;
            SendMessageW(g.toolbar, TB_SETBUTTONINFOW, (WPARAM)i, (LPARAM)&bi);
        }
    SendMessageW(g.toolbar, TB_AUTOSIZE, 0, 0);
    RECT r;
    if (n == (int)(sizeof b / sizeof b[0])) {
        SendMessageW(g.toolbar, TB_GETITEMRECT, n - 2, (LPARAM)&r);
        int eh = 20, ey = r.top + (r.bottom - r.top - eh) / 2;
        g.find_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, r.left + 2, ey,
                                      r.right - r.left - 4, eh, g.toolbar, (HMENU)(INT_PTR)ID_FIND_EDIT, nullptr, nullptr);
        SendMessageW(g.find_edit, EM_SETCUEBANNER, FALSE, (LPARAM)L"Find");
        if (!edit_base) edit_base = (WNDPROC)GetWindowLongPtrW(g.find_edit, GWLP_WNDPROC);
        SetWindowLongPtrW(g.find_edit, GWLP_WNDPROC, (LONG_PTR)edit_proc);
        if (g.font) SendMessageW(g.find_edit, WM_SETFONT, (WPARAM)g.font, TRUE);
    }
    if (!band) return;
    // the band: as high as a button, after the menu band on its row
    SIZE sz = {0, 0};
    SendMessageW(g.toolbar, TB_GETMAXSIZE, 0, (LPARAM)&sz);
    RECT item = {0, 0, 0, 0};
    SendMessageW(g.toolbar, TB_GETITEMRECT, 0, (LPARAM)&item);
    REBARBANDINFOW rb = {};
    rb.cbSize = sizeof rb;
    rb.fMask = RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE | RBBIM_ID | RBBIM_HEADERSIZE;
    rb.fStyle = RBBS_NOGRIPPER | RBBS_USECHEVRON;      // the menu band's row
    rb.hwndChild = g.toolbar;
    rb.wID = ID_TOOLBAR;
    rb.cxHeader = 30;                                  // the Explorer's: 4051's gap after Help
    rb.cxMinChild = (UINT)sz.cx; rb.cyMinChild = (UINT)(item.bottom - item.top); rb.cyChild = rb.cyMinChild;
    // the row's room left after the menu band (the rebar gives extra room to the last band wider than the first band's
    // minimum, else to the first: a toolbar narrower than the menu would be pushed to the right edge)
    rb.cx = 0x7fff;
    SendMessageW(g.rebar, RB_INSERTBANDW, 1, (LPARAM)&rb);
    trace("toolbar band %dx%d", (int)sz.cx, (int)(item.bottom - item.top));
}

void destroy_toolbar()
{
    if (!g.toolbar) return;
    if (in_band()) {
        int i = (int)SendMessageW(g.rebar, RB_IDTOINDEX, ID_TOOLBAR, 0);
        if (i >= 0) SendMessageW(g.rebar, RB_DELETEBAND, (WPARAM)i, 0);
    }
    if (GetFocus() == g.find_edit) SetFocus(g.view);
    DestroyWindow(g.toolbar);   // its edit with it
    g.toolbar = g.find_edit = nullptr;
}

void apply_font()
{
    if (g.font) DeleteObject(g.font);
    NONCLIENTMETRICSW ncm = {};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g.font = CreateFontIndirectW(&ncm.lfMessageFont);
    if (g.find_edit) SendMessageW(g.find_edit, WM_SETFONT, (WPARAM)g.font, TRUE);
    for (Doc* d : g.tabs)
        if (d->tree) SendMessageW(d->tree, WM_SETFONT, (WPARAM)g.font, TRUE);
    // the status bar the style's status font, as the Explorer's (its page part and the page edit too)
    HFONT sf = CreateFontIndirectW(&ncm.lfStatusFont);
    for (HWND h : { g.status, g.page_edit })
        if (h) SendMessageW(h, WM_SETFONT, (WPARAM)sf, TRUE);
    if (g.status_font) DeleteObject(g.status_font);
    g.status_font = sf;
}

// Markdown's body in the theme's UI font (the message font's family, as the dialogs' text); a change of it lays an open
// Markdown file out again
void apply_md_font()
{
    NONCLIENTMETRICSW ncm = {};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    FontFiles f = ui_font_files(WuxUtf8(ncm.lfMessageFont.lfFaceName));
    if (f == g.md_font) return;
    g.md_font = f;
    trace("markdown font %s", f.family.empty() ? "(sans-serif)" : f.family.c_str());
    for (Doc* d : g.tabs) {
        if (!d->eng) continue;
        d->eng->set_font(f);
        if (d->markdown && d->opened) with_doc(d, [] { reload_doc(); });
    }
}

// ---- the status bar's page part ----------------------------------------------------------------------------------------
// The page part of the status bar is the page navigation: [<] Page N of M [>], the arrows small buttons (the previous and
// the next page or spread, greyed at the ends), a click on the text the page number as an edit (Return goes there, Escape
// or a click elsewhere leaves it). Longhorn's and XP's viewers had no such part (Acrobat 6 had its page box and arrows in
// a toolbar at the bottom of the window): the layout is mupf's choice, the arrows mupf's glyphs.

// the part's arrows and text in the status bar's client coordinates; false without a status bar or a document
bool nav_rects(RECT* prev, RECT* text, RECT* next)
{
    RECT r;
    if (!g.status || !IsWindowVisible(g.status) || !SendMessageW(g.status, SB_GETRECT, 1, (LPARAM)&r)) return false;
    int cy = (r.top + r.bottom) / 2;
    *prev = { r.left + NAV_PAD, cy - NAV_ARROW / 2, r.left + NAV_PAD + NAV_ARROW, cy + NAV_ARROW / 2 };
    *next = { r.right - NAV_PAD - NAV_ARROW, cy - NAV_ARROW / 2, r.right - NAV_PAD, cy + NAV_ARROW / 2 };
    *text = { prev->right + NAV_PAD, r.top, next->left - NAV_PAD, r.bottom };
    return true;
}

void trace_nav()
{
    RECT p, t, n;
    if (!g.trace || !doc->opened || !nav_rects(&p, &t, &n)) return;
    // from the window's top left corner (its X window's, the menu bar under the XP themes included: a script adds where
    // that is on the screen), which a move of the window does not change
    RECT wr;
    GetWindowRect(g.wnd, &wr);
    for (RECT* r : { &p, &t, &n }) {
        MapWindowPoints(g.status, nullptr, (POINT*)r, 2);
        OffsetRect(r, -wr.left, -wr.top);
    }
    char b[128];
    snprintf(b, sizeof b, "pagenav %d %d %d %d %d %d", (int)(p.left + p.right) / 2, (int)(p.top + p.bottom) / 2,
             (int)(t.left + t.right) / 2, (int)(t.top + t.bottom) / 2, (int)(n.left + n.right) / 2, (int)(n.top + n.bottom) / 2);
    static std::string last;
    if (last != b) { last = b; trace("%s", b); }
}

// WM_DRAWITEM of the page part
void draw_nav(const DRAWITEMSTRUCT* di)
{
    RECT p, t, n;
    if (!nav_rects(&p, &t, &n)) return;
    HDC dc = di->hDC;
    bool on = doc->opened;
    bool can_prev = on && step_page(-1) >= 0, can_next = on && step_page(1) >= 0;
    if (on) {
        ImageList_Draw(g.glyphs, can_prev ? GL_PREV : GL_PREV_OFF, dc, p.left + (g.nav_pressed < 0), p.top + (g.nav_pressed < 0), ILD_NORMAL);
        ImageList_Draw(g.glyphs, can_next ? GL_NEXT : GL_NEXT_OFF, dc, n.left + (g.nav_pressed > 0), n.top + (g.nav_pressed > 0), ILD_NORMAL);
    }
    if (g.page_edit && IsWindowVisible(g.page_edit)) return;
    HGDIOBJ of = SelectObject(dc, g.status_font ? (HGDIOBJ)g.status_font : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    std::u16string w = W(g.status_text[1]);
    DrawTextW(dc, (LPCWSTR)w.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, of);
    trace_nav();
}

// a click on the text: the page number as an edit over it
void edit_page_number()
{
    RECT p, t, n;
    if (!doc->opened || !nav_rects(&p, &t, &n)) return;
    if (!g.page_edit) {
        g.page_edit = CreateWindowExW(0, L"EDIT", nullptr, WS_CHILD | WS_BORDER | ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL, 0, 0, 10, 10,
                                      g.status, (HMENU)(INT_PTR)ID_PAGE_EDIT, nullptr, nullptr);
        if (!edit_base) edit_base = (WNDPROC)GetWindowLongPtrW(g.page_edit, GWLP_WNDPROC);
        SetWindowLongPtrW(g.page_edit, GWLP_WNDPROC, (LONG_PTR)edit_proc);
        if (g.status_font) SendMessageW(g.page_edit, WM_SETFONT, (WPARAM)g.status_font, FALSE);
    }
    int h = std::min((int)(t.bottom - t.top) - 2, 18), w = std::min((int)(t.right - t.left), 48);
    MoveWindow(g.page_edit, (t.left + t.right - w) / 2, (t.top + t.bottom - h) / 2, w, h, FALSE);
    SetWindowTextW(g.page_edit, WS(std::to_string(doc->current + 1)));
    ShowWindow(g.page_edit, SW_SHOW);
    SetFocus(g.page_edit);
    SendMessageW(g.page_edit, EM_SETSEL, 0, -1);
    InvalidateRect(g.status, nullptr, FALSE);
    trace("page edit");
}

WNDPROC status_base = nullptr;
int layout_hit(POINT pt);
bool layout_enabled(int i);

// the status bar's clicks on the page part and the layout buttons
LRESULT CALLBACK status_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    RECT p, t, n;
    POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
    switch (msg) {
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        int b = layout_hit(pt);
        if (b >= 0) {
            if (layout_enabled(b)) {
                g.layout_pressed = b;
                SetCapture(h);
                InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        }
        if (doc->opened && nav_rects(&p, &t, &n)) {
            InflateRect(&p, NAV_PAD, NAV_PAD);
            InflateRect(&n, NAV_PAD, NAV_PAD);
            int dir = PtInRect(&p, pt) ? -1 : PtInRect(&n, pt) ? 1 : 0;
            if (dir && step_page(dir) >= 0) {
                g.nav_pressed = dir;
                SetCapture(h);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            if (PtInRect(&t, pt)) { edit_page_number(); return 0; }
        }
        break;
    }
    case WM_LBUTTONUP:
        if (g.layout_pressed >= 0) {
            int b = g.layout_pressed;
            g.layout_pressed = -1;
            ReleaseCapture();
            if (layout_hit(pt) == b && layout_enabled(b)) {
                trace("layoutbar press %d", b);
                command(b < 4 ? CMD_SINGLE + b : CMD_COVER);
            }
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (g.nav_pressed) {
            int dir = g.nav_pressed;
            g.nav_pressed = 0;
            ReleaseCapture();
            nav_rects(&p, &t, &n);
            RECT r = dir < 0 ? p : n;
            InflateRect(&r, NAV_PAD, NAV_PAD);
            if (PtInRect(&r, pt)) {
                trace("pagenav %s", dir < 0 ? "previous" : "next");
                command(dir < 0 ? CMD_PREV : CMD_NEXT);
            }
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        if (g.nav_pressed || g.layout_pressed >= 0) { g.nav_pressed = 0; g.layout_pressed = -1; InvalidateRect(h, nullptr, FALSE); }
        break;
    case WM_COMMAND:   // the page edit's notifications: nothing to do
        if ((HWND)lp == g.page_edit) return 0;
        break;
    }
    return CallWindowProcW(status_base, h, msg, wp, lp);
}

// ---- the status bar's layout part --------------------------------------------------------------------------------------
// Between the page part and the zoom: the page layouts as a group of small toggle buttons (Single Page, Continuous,
// Facing, Continuous - Facing), the one shown pressed, and after a gap Show Cover Page (pressed when on; with facing
// only). Acrobat 6 had its page layout buttons at the bottom of its window, beside the page navigation: the place is
// its; the glyphs are mupf's, the frames the style's toolbar buttons (Toolbar.BUTTON's checked and pressed; classic: a
// sunken edge). A reflowable document has no layouts: all greyed.
const int LAYOUT_BUTTONS = 5, LAYOUT_BTN = 22, LAYOUT_GAP = 6, LAYOUT_PAD = 3;

int layout_part_width() { return LAYOUT_PAD * 2 + LAYOUT_BUTTONS * LAYOUT_BTN + LAYOUT_GAP; }

// button i (0..3 the layouts, 4 the cover page) in the status bar's client coordinates; false without the part
bool layout_rect(int i, RECT* out)
{
    RECT r;
    if (!g.status || !IsWindowVisible(g.status) || !SendMessageW(g.status, SB_GETRECT, 2, (LPARAM)&r)) return false;
    int x = r.left + LAYOUT_PAD + i * LAYOUT_BTN + (i == 4 ? LAYOUT_GAP : 0);
    int h = std::min((int)(r.bottom - r.top), 20);
    int y = (r.top + r.bottom - h) / 2;
    *out = { x, y, x + LAYOUT_BTN, y + h };
    return x + LAYOUT_BTN <= r.right;
}

bool layout_enabled(int i) { return doc->opened && !doc->flow && (i < 4 || is_facing(doc->mode)); }
bool layout_checked(int i) { return i < 4 ? (int)doc->mode == i : doc->cover; }

void trace_layout_part()
{
    if (!g.trace) return;
    RECT wr;
    GetWindowRect(g.wnd, &wr);
    std::string s = "layoutbar";
    for (int i = 0; i < LAYOUT_BUTTONS; i++) {
        RECT r;
        if (!layout_rect(i, &r)) return;
        MapWindowPoints(g.status, nullptr, (POINT*)&r, 2);
        char b[48];
        snprintf(b, sizeof b, " %d,%d%s%s", (int)(r.left + r.right) / 2 - (int)wr.left, (int)(r.top + r.bottom) / 2 - (int)wr.top,
                 layout_checked(i) && layout_enabled(i) ? "*" : "", layout_enabled(i) ? "" : "-");
        s += b;
    }
    static std::string last;
    if (last != s) { last = s; trace("%s", s.c_str()); }
}

// WM_DRAWITEM of the layout part
void draw_layout_part(const DRAWITEMSTRUCT* di)
{
    HDC dc = di->hDC;
    if (!g.toolbar_theme && IsThemeActive()) g.toolbar_theme = OpenThemeData(g.status, L"Toolbar");
    for (int i = 0; i < LAYOUT_BUTTONS; i++) {
        RECT r;
        if (!layout_rect(i, &r)) break;
        bool on = layout_enabled(i), checked = on && layout_checked(i), down = on && g.layout_pressed == i;
        if (checked || down) {
            if (g.toolbar_theme) DrawThemeBackground(g.toolbar_theme, dc, TP_BUTTON, down ? TS_PRESSED : TS_CHECKED, &r, nullptr);
            else {
                RECT f = r;
                if (checked && !down) {   // classic: the checked button's lighter face (XP's dither, as a blend)
                    COLORREF a = GetSysColor(COLOR_3DFACE), b = GetSysColor(COLOR_3DHILIGHT);
                    HBRUSH br = CreateSolidBrush(RGB((GetRValue(a) + GetRValue(b)) / 2, (GetGValue(a) + GetGValue(b)) / 2,
                                                     (GetBValue(a) + GetBValue(b)) / 2));
                    FillRect(dc, &f, br);
                    DeleteObject(br);
                }
                DrawEdge(dc, &f, BDR_SUNKENOUTER, BF_RECT);
            }
        }
        int gl = (i < 4 ? GL_SINGLE + i : GL_COVER);
        int off = down || (checked && !g.toolbar_theme) ? 1 : 0;
        ImageList_Draw(g.glyphs, on ? gl : greyed(gl), dc, (r.left + r.right) / 2 - 8 + off, (r.top + r.bottom) / 2 - 8 + off, ILD_NORMAL);
    }
    trace_layout_part();
}

// a press on a layout button: which one (-1 none)
int layout_hit(POINT pt)
{
    for (int i = 0; i < LAYOUT_BUTTONS; i++) {
        RECT r;
        if (layout_rect(i, &r) && PtInRect(&r, pt)) return i;
    }
    return -1;
}

// ---- the Contents pane -------------------------------------------------------------------------------------------------

// the outline into the tree: an item a row, its children under it, expanded when the document says so
void fill_toc()
{
    if (!doc->tree) return;
    SendMessageW(doc->tree, WM_SETREDRAW, FALSE, 0);
    SendMessageW(doc->tree, TVM_DELETEITEM, 0, (LPARAM)TVI_ROOT);
    std::vector<HTREEITEM> parents, open;
    doc->toc_items.clear();
    doc->toc_at = -1;
    doc->toc_sel = -2;
    for (size_t i = 0; i < doc->toc.size(); i++) {
        const TocItem& t = doc->toc[i];
        int level = std::min(t.level, (int)parents.size());
        parents.resize(level);
        std::u16string text = W(t.title);
        TVINSERTSTRUCTW ins = {};
        ins.hParent = parents.empty() ? TVI_ROOT : parents.back();
        ins.hInsertAfter = TVI_LAST;
        ins.item.mask = TVIF_TEXT | TVIF_PARAM;
        ins.item.pszText = (LPWSTR)text.c_str();
        ins.item.lParam = (LPARAM)i;
        HTREEITEM h = (HTREEITEM)SendMessageW(doc->tree, TVM_INSERTITEMW, 0, (LPARAM)&ins);
        parents.push_back(h);
        doc->toc_items.push_back(h);
        if (t.open) open.push_back(h);
    }
    for (HTREEITEM h : open) SendMessageW(doc->tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)h);   // once the children are in
    SendMessageW(doc->tree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(doc->tree, nullptr, TRUE);
    trace("toc %zu", doc->toc.size());
    trace_toc();
}

// the trace of the rows on screen: "tocitem INDEX X Y TITLE", the middle of each row's text in root coordinates
void trace_toc()
{
    if (!g.trace || !doc->tree || !IsWindowVisible(doc->tree)) return;
    POINT lc = { (g.pane_locate.left + g.pane_locate.right) / 2, (g.pane_locate.top + g.pane_locate.bottom) / 2 };
    ClientToScreen(g.wnd, &lc);
    trace("locatebutton %d %d", (int)lc.x, (int)lc.y);   // its middle, in root coordinates
    for (HTREEITEM h = (HTREEITEM)SendMessageW(doc->tree, TVM_GETNEXTITEM, TVGN_FIRSTVISIBLE, 0); h;
         h = (HTREEITEM)SendMessageW(doc->tree, TVM_GETNEXTITEM, TVGN_NEXTVISIBLE, (LPARAM)h)) {
        RECT r;
        *(HTREEITEM*)&r = h;
        if (!SendMessageW(doc->tree, TVM_GETITEMRECT, TRUE, (LPARAM)&r)) continue;
        TVITEMW it = {};
        it.mask = TVIF_PARAM;
        it.hItem = h;
        SendMessageW(doc->tree, TVM_GETITEMW, 0, (LPARAM)&it);
        POINT c = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
        ClientToScreen(doc->tree, &c);
        if (it.lParam >= 0 && (size_t)it.lParam < doc->toc.size())
            trace("tocitem %d %d %d %s", (int)it.lParam, (int)c.x, (int)c.y, doc->toc[it.lParam].title.c_str());
    }
}

// to outline entry i: its page, the crumbs and the pane showing it (not another entry on the same page)
void go_entry(int i)
{
    if (i < 0 || (size_t)i >= doc->toc.size() || doc->toc[(size_t)i].page < 0) return;
    doc->toc_at = doc->toc_chosen = i;
    doc->toc_chosen_sy = -1;
    go_page(doc->toc[(size_t)i].page, doc->toc[(size_t)i].y);
    doc->toc_chosen_sy = doc->sy;   // (it stays while the view does: follow_toc)
    update_page_box();    // (go_page did not when the page stayed)
}

void toc_go(HTREEITEM h)
{
    if (!h) return;
    TVITEMW it = {};
    it.mask = TVIF_PARAM;
    it.hItem = h;
    if (!SendMessageW(doc->tree, TVM_GETITEMW, 0, (LPARAM)&it) || it.lParam < 0 || (size_t)it.lParam >= doc->toc.size()) return;
    trace("toc go %s page %d y %g", doc->toc[it.lParam].title.c_str(), doc->toc[it.lParam].page + 1, doc->toc[it.lParam].y);
    doc->toc_sel = (int)it.lParam;   // (the row is selected already)
    go_entry((int)it.lParam);
}

bool locate_enabled();

// the pane's title row: the name on the face colour and the close button's cross (the two of XP's Explorer bar), and
// left of the cross Locate in Contents (mupf's: a toolbar glyph, flat as the cross)
void paint_pane(HDC dc)
{
    if (IsRectEmpty(&g.pane)) return;
    RECT title = { g.pane.left, g.pane.top, g.pane.right, g.pane.top + PANE_TITLE };
    FillRect(dc, &title, GetSysColorBrush(COLOR_3DFACE));
    HGDIOBJ of = SelectObject(dc, g.font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    RECT tr = { title.left + 6, title.top, g.pane_locate.left - 4, title.bottom };
    DrawTextW(dc, L"Contents", -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, of);
    // Locate in Contents: flat as the cross, greyed when the entry the view is in is the row selected (nothing to locate)
    bool can = locate_enabled();
    ImageList_Draw(g.glyphs, can ? GL_LOCATE : greyed(GL_LOCATE), dc, (g.pane_locate.left + g.pane_locate.right) / 2 - 8,
                   (g.pane_locate.top + g.pane_locate.bottom) / 2 - 8, ILD_NORMAL);
    HPEN pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNTEXT));
    HGDIOBJ op = SelectObject(dc, pen);
    int cx = (g.pane_close.left + g.pane_close.right) / 2, cy = (g.pane_close.top + g.pane_close.bottom) / 2;
    for (int d = 0; d < 2; d++) {
        MoveToEx(dc, cx - 4 + d, cy - 4, nullptr); LineTo(dc, cx + 4 + d, cy + 4);
        MoveToEx(dc, cx + 3 + d, cy - 4, nullptr); LineTo(dc, cx - 5 + d, cy + 4);
    }
    SelectObject(dc, op);
    DeleteObject(pen);
}

// ---- the Longhorn header -----------------------------------------------------------------------------------------------
// Under the Longhorn themes the window has the Explorer's header (shell/lhheader.h): Back and Forward are mupf's history,
// the breadcrumb the document's name, then the outline's path to the page shown (the entries above the current one:
// "Part II > Chapter 4 > 4.2"), then the leaf "Page N of M"; a segment's drop-down lists the entries beside it and goes
// there (the document's: the top level). The address edit takes a page number. The header's search box is the Find box
// (with header_search off the toolbar's comes back); the favourites star is hidden: mupf keeps no favourites (a choice,
// not Longhorn's: its viewers had no header).

// the outline entry covering page p: the last one in the outline's order that starts on p or before it; -1 when none
int toc_entry_at(int p)
{
    // a Markdown file is one tall page: of the headings on the page shown, those above a point a quarter down the view
    float top = 1e30f;
    if (doc->markdown && p == doc->current && p >= 0 && (size_t)p < doc->lay.page.size() && !doc->lay.page[p].empty() && doc->rot == 0) {
        float x;
        px_to_page(0, doc->sy + g.vh / 4 - doc->lay.page[p].y, doc->sizes[p], doc->rot, doc->zoom, &x, &top);
        if (doc->sy <= doc->lay.page[p].y) top = -1;   // the page's top in view: the first heading
    }
    int at = -1;
    for (size_t i = 0; i < doc->toc.size(); i++)
        if (doc->toc[i].page >= 0 && (doc->toc[i].page < p || (doc->toc[i].page == p && (doc->toc[i].y <= top || at < 0)))) at = (int)i;
    return at;
}

// entry i and the entries above it, the top first
std::vector<int> toc_chain(int i)
{
    std::vector<int> out;
    for (int j = i, level = i >= 0 ? doc->toc[i].level + 1 : 0; j >= 0 && level > 0; j--)
        if (doc->toc[j].level < level) { out.insert(out.begin(), j); level = doc->toc[j].level; }
    return out;
}

// the entries at entry i's level under its parent (-1: the top level)
std::vector<int> toc_siblings(int parent)
{
    std::vector<int> out;
    int level = parent >= 0 ? doc->toc[parent].level + 1 : 0;
    for (size_t j = parent + 1; j < doc->toc.size(); j++) {
        if (doc->toc[j].level < level) break;
        if (doc->toc[j].level == level) out.push_back((int)j);
    }
    return out;
}

int toc_parent(int i)
{
    for (int j = i - 1; j >= 0; j--) if (doc->toc[j].level < doc->toc[i].level) return j;
    return -1;
}

std::string leaf_text()
{
    char b[64];
    snprintf(b, sizeof b, "Page %d of %d", doc->current + 1, doc->pages);
    return b;
}

// the entry the pane shows for entry i: i itself, or when a branch above it is collapsed the topmost collapsed one (the
// nearest ancestor on a visible row)
int toc_visible(int i)
{
    if (!doc->tree || i < 0 || (size_t)i >= doc->toc_items.size()) return i;
    for (int a : toc_chain(i)) {
        if (a == i) break;
        UINT st = (UINT)SendMessageW(doc->tree, TVM_GETITEMSTATE, (WPARAM)doc->toc_items[(size_t)a], TVIS_EXPANDED);
        if (!(st & TVIS_EXPANDED)) return a;
    }
    return i;
}

// selects row i (TVC_UNKNOWN: no jump) without expanding anything: TVM_SELECTITEM makes its row visible, expanding the
// branches above it, so only a row on view is given to it (toc_visible)
void toc_select(int i)
{
    if (!doc->tree) return;
    bool row = i >= 0 && (size_t)i < doc->toc_items.size();
    SendMessageW(doc->tree, TVM_SELECTITEM, TVGN_CARET, row ? (LPARAM)doc->toc_items[(size_t)i] : 0);
}

void update_locate();

// The Contents pane follows the page: the entry the page is in selected (Acrobat 7's). Nothing is expanded for it (XP's
// Explorer tree does not open a branch for a selection made from outside it): an entry in a collapsed branch is shown by
// its nearest ancestor on a visible row, and Locate in Contents (locate_toc) opens the way down to it. The entry gone to
// last (a row clicked, a crumb's entry: go_entry) stays while the view is where that put it (the last headings of a
// Markdown file, which cannot be scrolled to the view's top, would else give the one above them), and among the entries
// that start on the same page of a paged document while the page does.
void follow_toc()
{
    int at = doc->opened ? toc_entry_at(doc->current) : -1;
    int chosen = doc->toc_chosen;
    if (chosen >= 0 && (size_t)chosen < doc->toc.size() && at >= 0 &&
        (doc->toc_chosen_sy < 0 || doc->sy == doc->toc_chosen_sy || (!doc->markdown && doc->toc[(size_t)chosen].page == doc->toc[(size_t)at].page)))
        at = chosen;
    else doc->toc_chosen = -1;
    doc->toc_at = at;
    int shown = toc_visible(at);
    if (shown == doc->toc_sel) return;
    doc->toc_sel = shown;
    toc_select(shown);
    if (doc->tree && shown >= 0) {
        if (shown == at) trace("toc follows %d %s", at, doc->toc[(size_t)at].title.c_str());
        else trace("toc follows %d %s (shown %d %s)", at, doc->toc[(size_t)at].title.c_str(), shown, doc->toc[(size_t)shown].title.c_str());
    }
    update_locate();
}

// Locate in Contents (Ctrl+Shift+L, the button in the pane's title row): the branches down to the entry the view is in
// opened and that entry selected; the pane shown first when it was not
void locate_toc()
{
    if (!doc->opened || !doc->tree) return;
    if (!g.show_toc) { g.show_toc = true; layout_chrome(); }
    int at = doc->toc_at;
    if (at < 0 || (size_t)at >= doc->toc_items.size()) return;
    for (int a : toc_chain(at))
        if (a != at) SendMessageW(doc->tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)doc->toc_items[(size_t)a]);
    doc->toc_sel = at;
    toc_select(at);
    trace("toc located %d %s", at, doc->toc[(size_t)at].title.c_str());
    trace_toc();
    update_locate();
}

// there is somewhere to locate: the entry the view is in is not the row selected (a branch above it collapsed)
bool locate_enabled() { return doc->opened && doc->toc_at >= 0 && doc->toc_sel != doc->toc_at; }

void update_locate()
{
    if (!fg()) return;
    static int traced = -1;
    int on = locate_enabled();
    if (on != traced) trace("locate %s", (traced = on) ? "on" : "off");
    if (!IsRectEmpty(&g.pane_locate)) InvalidateRect(g.wnd, &g.pane_locate, TRUE);
}

void update_header()
{
    if (!g.header || !fg()) return;
    if (!doc->opened) {
        if (!g.crumbs_for.empty()) { g.crumbs_for.clear(); shell::lhheader::set_crumbs({}); }
        return;
    }
    std::string name = doc_name();
    int at = doc->toc_at;
    std::string key = doc->path + "\n" + std::to_string(at);
    shell::lhheader::set_address(std::to_string(doc->current + 1));
    if (key == g.crumbs_for) {
        shell::lhheader::set_leaf(leaf_text());
    } else {
        g.crumbs_for = key;
        std::vector<shell::lhheader::Crumb> crumbs;
        shell::lhheader::Crumb file;
        file.text = name;
        file.key = "doc";
        file.icon = "pdf";
        file.dropdown = !doc->toc.empty();
        file.tip = doc->toc.empty() ? "" : "Contents";
        crumbs.push_back(file);
        for (int i : toc_chain(at)) {
            shell::lhheader::Crumb c;
            c.text = doc->toc[(size_t)i].title;
            c.key = "toc:" + std::to_string(i);
            c.tip = "Entries next to " + c.text;
            crumbs.push_back(c);
        }
        shell::lhheader::Crumb leaf;
        leaf.text = leaf_text();
        leaf.key = "page";
        leaf.dropdown = false;
        crumbs.push_back(leaf);
        shell::lhheader::set_crumbs(crumbs);
        std::string shown;
        for (const auto& c : crumbs) shown += (shown.empty() ? "" : " > ") + c.text;
        trace("crumbs %s", shown.c_str());
    }
    shell::lhheader::set_title(doc->title.empty() ? name : doc->title);
}

// a crumb's drop-down: the entries beside it (the document's crumb: the top level), the one on the path bold; children:
// the entries under it (vision's header_crumb_menu = children)
std::vector<shell::lhheader::Entry> header_entries(int i, bool children)
{
    std::vector<int> chain = toc_chain(doc->toc_at);
    // crumb 0 the document, 1..chain.size() the outline's entries
    int entry = i >= 1 && (size_t)i <= chain.size() ? chain[(size_t)i - 1] : -1;
    int parent = children ? entry : entry >= 0 ? toc_parent(entry) : -1;
    if (i == 0 && !children) parent = -1;
    std::vector<int> list = toc_siblings(parent);
    int bold = children ? ((size_t)i < chain.size() ? chain[(size_t)i] : -1) : i == 0 ? (chain.empty() ? -1 : chain[0]) : entry;
    std::vector<shell::lhheader::Entry> out;
    for (int j : list) {
        shell::lhheader::Entry e;
        e.text = doc->toc[(size_t)j].title;
        e.key = "toc:" + std::to_string(j);
        e.bold = j == bold;
        out.push_back(e);
        if (out.size() >= 250) break;
    }
    return out;
}

void header_go(const std::string& key)
{
    trace("header go %s", key.c_str());
    if (key == "doc") go_page(0);
    else if (!key.compare(0, 4, "toc:")) go_entry(atoi(key.c_str() + 4));
    update_toolbar();
}

// the history's drop-down (the Explorer's: the places, the nearest first): the pages Back or Forward would go to
void header_history(bool back, int x, int y)
{
    std::vector<Place>& from = back ? doc->back_pages : doc->fwd_pages;
    HMENU m = CreatePopupMenu();
    int n = 0;
    for (int k = (int)from.size() - 1; k >= 0 && n < 12; k--, n++) {
        const Place& pl = from[(size_t)k];
        int p = pl.page, at = pl.path == doc->path ? toc_entry_at(p) : -1;
        std::string t = pl.path != doc->path ? base_of(pl.path)
                                          : "Page " + std::to_string(p + 1) + (at >= 0 ? " - " + doc->toc[(size_t)at].title : "");
        AppendMenuW(m, MF_STRING, (UINT)n + 1, WS(t));
    }
    int cmd = n ? TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD, x, y, 0, g.wnd, nullptr) : 0;
    DestroyMenu(m);
    for (int k = 0; k < cmd; k++) command(back ? CMD_BACK : CMD_FORWARD);
}

void layout_chrome();

// The header's size: the Small one (4074's Toolbar Size > Small, the file dialog's: one row under the frame's caption,
// which keeps the title) unless View > Large Header asks for the Explorer's (its header_size, else the theme's
// Explorer.navbar_preset, else Medium); flxp.ini's mupf_header_size wins over both. Which mupf should have is not decided:
// the toggle is there to compare them.
void configure_header()
{
    shell::lhheader::configure("mupf_", g.large_header ? "" : "small");
}

LRESULT menu_draw(NMTBCUSTOMDRAW* cd, bool active) { return lhbar::custom_draw(cd, active, nullptr); }

// the header when the session theme wants the Longhorn chrome, none when not (at the start and on a theme switch)
void sync_header()
{
    bool want = shell::lhheader::want_longhorn();
    if (want == (g.header != nullptr)) return;
    if (want) {
        shell::lhheader::set_lhwm(shell::lhheader::lhwm_running());   // under another window manager: the Small size
        configure_header();
        shell::lhheader::hide(shell::lhheader::SHOW_FAVORITES);
        shell::lhheader::Callbacks cb;
        cb.go = header_go;
        cb.entries = header_entries;
        cb.address = [](const std::string& text) {
            int n = atoi(text.c_str());
            if (n >= 1 && n <= doc->pages) go_page(n - 1);
            update_toolbar();
        };
        cb.command = [](int id) { command(id == shell::lhheader::TRAVEL_BACK ? CMD_BACK : CMD_FORWARD); };
        cb.history = header_history;
        // the search box is the Find box: Return searches (Shift+Return backwards), Escape clears the search; nothing while
        // typing (a search runs over the whole document)
        cb.filter = [](const std::string&) {};
        cb.done = [](bool keep) {
            if (keep) find(GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
            else { start_search(""); SetFocus(g.view); }
            update_toolbar();
        };
        g.header = shell::lhheader::create(g.wnd, cb);
        g.header_find = shell::lhheader::shown(shell::lhheader::SHOW_SEARCH) && shell::lhheader::search_box();
        trace("find box %s", g.header_find ? "header" : "toolbar");
        // the menu below the header and the toolbar on its row: the Explorer's rebar (its styles) with the menu band and,
        // on the same row, the toolbar's band, on the 4051 command bar's gradient (lhbar)
        SetMenu(g.wnd, nullptr);
        g.rebar = CreateWindowExW(WS_EX_TOOLWINDOW, REBARCLASSNAMEW, nullptr,
                                  WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | RBS_VARHEIGHT | RBS_BANDBORDERS |
                                  RBS_AUTOSIZE | CCS_NODIVIDER | CCS_NOPARENTALIGN, 0, 0, 0, 0, g.wnd, (HMENU)(INT_PTR)ID_REBAR,
                                  nullptr, nullptr);
        REBARINFO rbi = { sizeof rbi, 0, nullptr };
        SendMessageW(g.rebar, RB_SETBARINFO, 0, (LPARAM)&rbi);
        menuband::create(g.rebar, g.wnd, g.menu, ID_MENUBAND);
        destroy_toolbar();
        make_toolbar(true);
        if (lhbar::enabled()) {
            lhbar::attach(g.rebar);
            menuband::set_custom_draw(menu_draw);
        }
        shell::lhheader::extend_frame(g.wnd);
        shell::lhheader::set_active(shell::lhheader::frame_active(g.wnd, GetForegroundWindow() == g.wnd));
        g.crumbs_for.clear();
        update_header();
        update_toolbar();
    } else {
        shell::lhheader::destroy();
        g.header = nullptr;
        g.header_find = false;
        destroy_toolbar();
        lhbar::detach(g.rebar);
        menuband::set_custom_draw(nullptr);
        DestroyWindow(g.rebar);
        g.rebar = nullptr;
        menuband::forget();
        make_toolbar(false);
        if (!g.fullscreen) SetMenu(g.wnd, g.menu);
        shell::lhheader::unextend_frame(g.wnd);
        trace("header none");
    }
    RedrawWindow(g.wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

// ---- the frame's layout ------------------------------------------------------------------------------------------------

void layout_chrome()
{
    RECT rc;
    GetClientRect(g.wnd, &rc);
    bool tb = g.show_toolbar && !g.fullscreen, sb = g.show_status && !g.fullscreen;
    bool band = in_band();
    if (band) {
        int i = (int)SendMessageW(g.rebar, RB_IDTOINDEX, ID_TOOLBAR, 0);
        if (i >= 0) SendMessageW(g.rebar, RB_SHOWBAND, (WPARAM)i, g.show_toolbar);
    } else ShowWindow(g.toolbar, tb ? SW_SHOW : SW_HIDE);
    ShowWindow(g.status, sb ? SW_SHOW : SW_HIDE);
    int top = 0, bottom = rc.bottom;
    if (g.header) {
        ShowWindow(g.header, g.fullscreen ? SW_HIDE : SW_SHOW);
        if (!g.fullscreen) {
            shell::lhheader::relayout(rc.right, shell::lhheader::height());
            top = shell::lhheader::height();
            static int traced = -1;     // the header's rows, on every change (the frame's caption decides them)
            if (top != traced) trace("header %d rows", traced = top);
        }
    }
    if (g.rebar) {
        ShowWindow(g.rebar, g.fullscreen ? SW_HIDE : SW_SHOW);
        if (!g.fullscreen) {
            int h = (int)SendMessageW(g.rebar, RB_GETBARHEIGHT, 0, 0);
            MoveWindow(g.rebar, 0, top, rc.right, h, TRUE);
            top += h;
            static int traced = -1;     // the row's height (the menu band's and the toolbar's)
            if (h != traced) trace("rebar %d rows", traced = h);
        }
    }
    if (tb && !band) {
        SetWindowPos(g.toolbar, nullptr, 0, top, rc.right, 10, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
        SendMessageW(g.toolbar, TB_AUTOSIZE, 0, 0);
        RECT t;
        GetWindowRect(g.toolbar, &t);
        top += t.bottom - t.top;
    }
    // the tab bar: under the toolbar (Firefox 4's on XP: the tabs over the page), under the Longhorn header's menu band
    // (Firefox's Longhorn navigation: the tabs under the band, over the page)
    if (tbar.wnd) {
        bool shown = tabbar_shown();
        if (shown) {
            int th = tabbar_height();
            MoveWindow(tbar.wnd, 0, top, rc.right, th, TRUE);
            top += th;
            static int traced = -1;
            if (th != traced) trace("tabbar %d rows", traced = th);
        }
        ShowWindow(tbar.wnd, shown ? SW_SHOWNA : SW_HIDE);
        InvalidateRect(tbar.wnd, nullptr, FALSE);
    }
    if (sb) {
        SendMessageW(g.status, WM_SIZE, 0, 0);
        RECT s;
        GetWindowRect(g.status, &s);
        bottom -= s.bottom - s.top;
        status_parts();
    }
    // the compiler's diagnostics: across the window under the pages, above the status bar
    bool errs = g.errors && g.errors_on && !g.fullscreen;
    if (g.errors) ShowWindow(g.errors, errs ? SW_SHOWNA : SW_HIDE);
    if (errs) {
        TEXTMETRICW tm = {};
        HDC dc = GetDC(g.errors);
        HGDIOBJ of = SelectObject(dc, GetStockObject(ANSI_FIXED_FONT));
        GetTextMetricsW(dc, &tm);
        SelectObject(dc, of);
        ReleaseDC(g.errors, dc);
        int h = std::min(ERROR_LINES * (int)std::max(8L, (long)tm.tmHeight) + 6, std::max(0, (bottom - top) / 2));
        bottom -= h;
        MoveWindow(g.errors, 0, bottom, rc.right, h, TRUE);
    }
    int left = 0;
    bool pane = g.show_toc && !g.fullscreen;
    for (Doc* d : g.tabs) if (d != g.active && d->tree) ShowWindow(d->tree, SW_HIDE);   // (the active tab's pane alone)
    ShowWindow(g.active->tree, pane ? SW_SHOW : SW_HIDE);
    if (pane) {
        int w = std::max(PANE_MIN, std::min(g.toc_w, (int)rc.right - PANE_MIN));
        g.pane = { 0, top, w, bottom };
        g.pane_close = { w - 4 - 16, top + (PANE_TITLE - 14) / 2, w - 4, top + (PANE_TITLE - 14) / 2 + 14 };
        g.pane_locate = { g.pane_close.left - 4 - 18, top + (PANE_TITLE - 18) / 2, g.pane_close.left - 4, top + (PANE_TITLE - 18) / 2 + 18 };
        MoveWindow(g.active->tree, 0, top + PANE_TITLE, w, std::max(1, bottom - top - PANE_TITLE), TRUE);
        left = w + SPLITTER;
    } else g.pane = g.pane_close = g.pane_locate = {};
    InvalidateRect(g.wnd, nullptr, TRUE);
    MoveWindow(g.view, left, top, std::max(1, (int)rc.right - left), std::max(1, bottom - top), TRUE);
    update_menu();
    trace_toc();
    trace_nav();   // (the status bar may have moved without being drawn again)
    trace_layout_part();
}

// ---- the view's window -------------------------------------------------------------------------------------------------

const Link* link_at(int vx, int vy)
{
    Anchor a = anchor_at(vx, vy);
    if (a.page < 0 || a.fx < 0 || a.fx > 1 || a.fy < 0 || a.fy > 1) return nullptr;
    auto it = doc->links.find(a.page);
    if (it == doc->links.end()) return nullptr;
    const Box& b = doc->lay.page[a.page];
    float x, y;
    px_to_page(a.fx * b.w, a.fy * b.h, doc->sizes[a.page], doc->rot, doc->zoom, &x, &y);
    for (const Link& l : it->second)
        if (x >= l.rect.x0 && x <= l.rect.x1 && y >= l.rect.y0 && y <= l.rect.y1) return &l;
    return nullptr;
}

// a link's file on this machine: a file: URI's path, or a relative reference (no scheme) from the document's directory,
// %XX decoded; the fragment (after '#') apart. "" for a web address.
std::string local_target(const std::string& uri, std::string* fragment)
{
    std::string u = uri;
    size_t hash = u.find('#');
    if (hash != std::string::npos) { *fragment = u.substr(hash + 1); u.resize(hash); }
    bool file = !u.compare(0, 7, "file://");
    if (file) u = u.substr(7);
    else {
        size_t colon = u.find(':'), slash = u.find('/');
        if (colon != std::string::npos && (slash == std::string::npos || colon < slash)) return "";   // a scheme
    }
    std::string path;
    for (size_t i = 0; i < u.size(); i++) {
        if (u[i] == '%' && i + 2 < u.size() && isxdigit((unsigned char)u[i + 1]) && isxdigit((unsigned char)u[i + 2])) {
            path += (char)strtol(u.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else path += u[i];
    }
    if (path.empty()) return "";
    if (path[0] != '/') {
        size_t slash = doc->path.rfind('/');
        path = (slash == std::string::npos ? std::string(".") : doc->path.substr(0, slash)) + "/" + path;
    }
    return path;
}

void follow(const Link& l)
{
    if (l.page >= 0) { trace("link page %d", l.page + 1); go_page(l.page, l.y); return; }
    trace("link %s", l.uri.c_str());
    std::string fragment, target = local_target(l.uri, &fragment);
    struct stat st;
    if (!target.empty() && stat(target.c_str(), &st) == 0) {
        // another Markdown file in this window, Back returning here (a README's links to its docs); any other file
        // to its program
        if (S_ISREG(st.st_mode) && md::is_markdown(target)) {
            doc->back_pages.push_back(here_place(true));
            doc->fwd_pages.clear();
            Place p;
            p.path = target;
            open_place(p, fragment);
            return;
        }
        std::string err;
        if (!shell::spawn({ "xdg-open", target }, "", &err)) shell::message_box(g.wnd, "mupf", err, MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    std::string err;
    if (!shell::spawn({ "xdg-open", l.uri }, "", &err)) shell::message_box(g.wnd, "mupf", err, MB_OK | MB_ICONEXCLAMATION);
}

// ---- the middle button: Firefox's autoscroll ----
//
// Held down and moved, the view scrolls toward the pointer at a speed that grows with its distance from where the button went
// down, until the button comes up; clicked without moving, the same stays on (the pointer steers it) until the next click
// or key. The speed is after Firefox's (AutoScrollChild's accelerate()): a distance of d pixels scrolls
// (d/12)^1.5 - 1 pixels every 20 ms, nothing within 12 pixels. Across too when the pages are wider than the view.
// The pointer is read at every step (the timer message's GetMessagePos), not from WM_MOUSEMOVE alone: as in Firefox it
// steers from anywhere on the screen, beyond the window's edge and over another window too, where the sticky mode (no
// button held, so no implicit grab) gets no motion events. The pointer is the cursor theme's all-scroll (IDC_SIZEALL; wux falls back to the core
// cursor font's fleur when the theme has none), not XP's reader-mode cursors (user32's OCR_RDR2DIM, OCR_RDRNORTH ...),
// which are not among wux's cursors; where the mode began, the origin mark (paint_autoscroll_mark).

double autoscroll_speed(int d)
{
    double v = d / 12.0;
    if (v > 1) return v * sqrt(v) - 1;
    if (v < -1) return v * sqrt(-v) + 1;
    return 0;
}

bool autoscroll_across() { return !doc->lay.flow && doc->lay.width > g.vw; }

// The origin mark, where the button went down, over the pages while the mode is on: IE's and Firefox's round grey mark with
// its arrow heads, after XP's reader-mode origin (user32 draws one at the click). The bitmap is not ours to copy, so it is
// drawn here into the back buffer, antialiased (4x4 samples a pixel). The look is a choice: 28 px across, a near-white fill
// at 90% (Firefox's mark is translucent too), a 1 px grey edge, a dark dot in the middle and dark arrow heads up and down,
// left and right as well when the view scrolls across.
const int MARK_R = 14;

RECT autoscroll_mark_rect()
{
    return { g.auto_at.x - MARK_R - 1, g.auto_at.y - MARK_R - 1, g.auto_at.x + MARK_R + 2, g.auto_at.y + MARK_R + 2 };
}

void paint_autoscroll_mark()
{
    if (!g.autoscroll || !g.bits) return;
    bool across = autoscroll_across();
    const double r = MARK_R, edge = 1.25;
    // an arrow head pointing up, its tip 11 px from the middle, 9 px wide at its base 4.5 px nearer (in its own frame)
    auto head = [](double x, double y) { return y >= -11 && y <= -6.5 && fabs(x) <= y + 11; };
    RECT b = autoscroll_mark_rect();
    for (int y = std::max((int)g.clip.top, (int)b.top); y < std::min((int)g.clip.bottom, (int)b.bottom); y++)
        for (int x = std::max((int)g.clip.left, (int)b.left); x < std::min((int)g.clip.right, (int)b.right); x++) {
            double cr = 0, cg = 0, cb = 0, ca = 0;   // premultiplied, summed over the samples
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    double dx = x + (sx + .5) / 4 - (g.auto_at.x + .5), dy = y + (sy + .5) / 4 - (g.auto_at.y + .5);
                    double d = sqrt(dx * dx + dy * dy);
                    if (d > r) continue;
                    bool dark = d <= 1.75 || head(dx, dy) || head(dx, -dy) || (across && (head(dy, dx) || head(dy, -dx)));
                    uint32_t c = dark ? 0x303030 : d > r - edge ? 0x808080 : 0xf8f8f8;
                    double a = dark || d > r - edge ? 1 : .9;
                    cr += a * (c >> 16 & 255);
                    cg += a * (c >> 8 & 255);
                    cb += a * (c & 255);
                    ca += a;
                }
            if (ca <= 0) continue;
            cr /= 16; cg /= 16; cb /= 16; ca /= 16;
            uint32_t& px = g.bits[(size_t)y * g.bw + x];
            int nr = (int)((px >> 16 & 255) * (1 - ca) + cr + .5), ng = (int)((px >> 8 & 255) * (1 - ca) + cg + .5),
                nb = (int)((px & 255) * (1 - ca) + cb + .5);
            px = 0xff000000u | (uint32_t)nr << 16 | (uint32_t)ng << 8 | (uint32_t)nb;
        }
}

// the mode ends: by a click, a key, the button up after a move, the wheel, or the capture taken away (release: false)
void autoscroll_end(bool release)
{
    if (!g.autoscroll) return;
    g.autoscroll = g.auto_sticky = false;
    KillTimer(g.view, TIMER_AUTOSCROLL);
    RECT m = autoscroll_mark_rect();
    InvalidateRect(g.view, &m, FALSE);
    if (release && GetCapture() == g.view) ReleaseCapture();
    SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
    update_toolbar();
    trace("autoscroll off %d,%d", doc->sx, doc->sy);
}

void autoscroll_stop() { autoscroll_end(true); }

void autoscroll_start(POINT at)
{
    g.autoscroll = true;
    g.auto_sticky = g.auto_moved = false;
    g.auto_at = g.auto_pt = at;
    g.auto_rx = g.auto_ry = 0;
    g.auto_tick = GetTickCount();
    SetCapture(g.view);
    SetTimer(g.view, TIMER_AUTOSCROLL, AUTOSCROLL_TICK, nullptr);
    SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_SIZEALL));
    RECT m = autoscroll_mark_rect();
    InvalidateRect(g.view, &m, FALSE);
    trace("autoscroll on %d,%d", doc->sx, doc->sy);
}

// the pointer at p (in the view): where the mode steers to; a move of more than 3 px makes the button's release end it
void autoscroll_pointer(POINT p)
{
    g.auto_pt = p;
    if (abs(p.x - g.auto_at.x) + abs(p.y - g.auto_at.y) > 3) g.auto_moved = true;
}

// a step, the pointer where it is on the screen: the distance scrolled; traced as "autoscroll step TICK DX,DY SX,SY" (TICK
// GetTickCount's)
void autoscroll_step(POINT screen)
{
    ScreenToClient(g.view, &screen);
    autoscroll_pointer(screen);
    DWORD now = GetTickCount();
    double frames = std::min(5.0, (now - g.auto_tick) / 20.0);   // Firefox's time compensation, a step a 20 ms
    g.auto_tick = now;
    bool across = autoscroll_across();
    g.auto_rx += across ? autoscroll_speed(g.auto_pt.x - g.auto_at.x) * frames : 0;
    g.auto_ry += autoscroll_speed(g.auto_pt.y - g.auto_at.y) * frames;
    int dx = (int)g.auto_rx, dy = (int)g.auto_ry;
    g.auto_rx -= dx;
    g.auto_ry -= dy;
    int sx = doc->sx, sy = doc->sy;
    if (dx || dy) scroll_to(doc->sx + dx, doc->sy + dy);
    trace("autoscroll step %u %d,%d %d,%d", (unsigned)now, doc->sx - sx, doc->sy - sy, doc->sx, doc->sy);
}

// mupdf's keys (its viewer's, mupdf-gl and mupdf-x11 alike), which mupf takes as they are where they do not clash with
// Acrobat's: , and . the previous and next page (< and > ten pages), W H Z fit width, height and page, + and - zoom, j k h
// l a line down, up, left and right, g the first page (a number typed before it: that page) and G the last, / the Find
// box, n N the next and previous match, r reload, q quit. In a reflowable document a page is a screen (page_key, go_end).
bool char_key(WCHAR c)
{
    if (c >= '0' && c <= '9') {
        g.count = std::min(g.count * 10 + (c - '0'), 1000000);
        return true;
    }
    int count = g.count;
    g.count = 0;
    switch (c) {
    case ',': page_key(-1); break;
    case '.': page_key(1); break;
    case '<': case '>':
        if (doc->lay.flow) for (int i = 0; i < 10; i++) scroll_screen(c == '<' ? -1 : 1);
        else if (doc->opened) go_page(std::max(0, std::min(doc->pages - 1, doc->current + (c == '<' ? -10 : 10))), 0, false);
        break;
    case 'W': command(CMD_FIT_WIDTH); break;
    case 'Z': command(CMD_FIT_PAGE); break;
    case 'H':
        if (doc->opened) { set_zoom(Z_FIT_HEIGHT, 0, top_anchor()); go_page(doc->current, 0, false); }
        break;
    case '+': command(CMD_ZOOM_IN); break;
    case '-': command(CMD_ZOOM_OUT); break;
    case 'j': scroll_lines(LINE); break;
    case 'k': scroll_lines(-LINE); break;
    case 'h': scroll_to(doc->sx - LINE, doc->sy); break;
    case 'l': scroll_to(doc->sx + LINE, doc->sy); break;
    case 'g':
        if (count > 0 && doc->opened) go_page(std::min(count, doc->pages) - 1);
        else go_end(-1);
        break;
    case 'G': go_end(1); break;
    case '/': command(CMD_FIND); break;
    case 'n': command(CMD_FIND_NEXT); break;
    case 'N': command(CMD_FIND_PREV); break;
    case 'r': command(CMD_RELOAD); break;
    case 'q': command(CMD_EXIT); break;
    default: return false;
    }
    trace("key %c", (char)c);
    return true;
}

LRESULT CALLBACK view_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        if (!g.in_layout) relayout(resize_anchor());
        return 0;
    case WM_TIMER:
        if (wp == TIMER_REFLOW) { reflow(); return 0; }
        if (wp == TIMER_AUTOSCROLL) {
            DWORD at = GetMessagePos();
            if (g.autoscroll) autoscroll_step({ (short)LOWORD(at), (short)HIWORD(at) });
            return 0;
        }
        break;
    case WM_MBUTTONDOWN:
        SetFocus(hwnd);
        if (!g.autoscroll_on) return 0;
        if (g.autoscroll) autoscroll_stop();   // a click ends the sticky mode
        else autoscroll_start({ (short)LOWORD(lp), (short)HIWORD(lp) });
        return 0;
    case WM_MBUTTONUP:
        if (!g.autoscroll_on) return 0;
        if (g.autoscroll && !g.auto_sticky) {
            if (g.auto_moved) autoscroll_stop();
            else { g.auto_sticky = true; trace("autoscroll sticky"); }   // a click: on until the next click or key
        }
        return 0;
    case WM_RBUTTONDOWN:
        if (g.autoscroll) { autoscroll_stop(); return 0; }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        paint_view(dc, ps.rcPaint);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_VSCROLL: case WM_HSCROLL: {
        bool v = msg == WM_VSCROLL;
        SCROLLINFO si = {};
        si.cbSize = sizeof si;
        si.fMask = SIF_ALL;
        GetScrollInfo(hwnd, v ? SB_VERT : SB_HORZ, &si);
        int pos = v ? doc->sy : doc->sx, page = v ? g.vh : g.vw;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= LINE; break;
        case SB_LINEDOWN: pos += LINE; break;
        case SB_PAGEUP: pos -= page - LINE; break;
        case SB_PAGEDOWN: pos += page - LINE; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = 1 << 30; break;
        default: return 0;
        }
        if (v) scroll_to(doc->sx, pos);
        else scroll_to(pos, doc->sy);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (g.autoscroll) autoscroll_stop();
        g.wheel += (short)HIWORD(wp);
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &p);
        // a notch: the system's wheel lines (SPI_GETWHEELSCROLLLINES, a screen for WHEEL_PAGESCROLL) of LINE pixels down;
        // with Shift its wheel characters across (Firefox's Shift+wheel), LINE pixels each
        UINT lines = 3, chars = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        SystemParametersInfoW(SPI_GETWHEELSCROLLCHARS, 0, &chars, 0);
        while (g.wheel >= WHEEL_DELTA || g.wheel <= -WHEEL_DELTA) {
            bool up = g.wheel > 0;
            g.wheel += up ? -WHEEL_DELTA : WHEEL_DELTA;
            if (LOWORD(wp) & MK_CONTROL) {
                if (doc->opened) set_zoom(Z_CUSTOM, up ? zoom_in(doc->zoom) : zoom_out(doc->zoom), anchor_at(p.x, p.y));
            } else if (LOWORD(wp) & MK_SHIFT) scroll_to(doc->sx + (up ? -1 : 1) * (int)std::min(chars, 100u) * LINE, doc->sy);
            else if (lines == WHEEL_PAGESCROLL) scroll_screen(up ? -1 : 1);
            else scroll_lines((up ? -1 : 1) * (int)std::min(lines, 100u) * LINE);
        }
        update_toolbar();
        return 0;
    }
    case WM_MOUSEHWHEEL:
        scroll_to(doc->sx + ((short)HIWORD(wp) > 0 ? 3 : -3) * LINE, doc->sy);
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        if (g.autoscroll) { autoscroll_stop(); return 0; }   // the click that ends the sticky mode does nothing else
        g.panning = true;
        g.pan_moved = false;
        g.pan_at = { (short)LOWORD(lp), (short)HIWORD(lp) };
        g.pan_sx = doc->sx;
        g.pan_sy = doc->sy;
        SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (g.autoscroll) { autoscroll_pointer({ (short)LOWORD(lp), (short)HIWORD(lp) }); return 0; }
        if (g.panning) {
            int dx = (short)LOWORD(lp) - g.pan_at.x, dy = (short)HIWORD(lp) - g.pan_at.y;
            if (abs(dx) + abs(dy) > 3) g.pan_moved = true;
            if (g.pan_moved) scroll_to(g.pan_sx - dx, g.pan_sy - dy);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g.panning) {
            g.panning = false;
            ReleaseCapture();
            if (!g.pan_moved) {
                const Link* l = link_at((short)LOWORD(lp), (short)HIWORD(lp));
                if (l) { Link copy = *l; follow(copy); }
            }
            update_toolbar();
        }
        return 0;
    case WM_CAPTURECHANGED:
        g.panning = false;
        if (g.autoscroll && (HWND)lp != hwnd) autoscroll_end(false);
        return 0;
    case WM_SETCURSOR:
        if (g.autoscroll) { SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_SIZEALL)); return TRUE; }
        if (LOWORD(lp) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hwnd, &p);
            LPCWSTR c = g.panning && g.pan_moved ? (LPCWSTR)IDC_SIZEALL : link_at(p.x, p.y) ? (LPCWSTR)IDC_HAND : (LPCWSTR)IDC_ARROW;
            SetCursor(LoadCursorW(nullptr, c));
            return TRUE;
        }
        break;
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
        bool hscroll = doc->lay.width > g.vw && !doc->lay.flow;
        switch (wp) {
        case VK_UP: scroll_lines(-LINE); break;
        case VK_DOWN: scroll_lines(LINE); break;
        // a reflowable document's column is never wider than the view: Left and Right a screen, as Page Up and Down
        case VK_LEFT: if (hscroll) scroll_to(doc->sx - LINE, doc->sy); else page_key(-1); break;
        case VK_RIGHT: if (hscroll) scroll_to(doc->sx + LINE, doc->sy); else page_key(1); break;
        case VK_PRIOR: page_key(-1); break;
        case VK_NEXT: page_key(1); break;
        case VK_SPACE: scroll_screen(shift ? -1 : 1); break;
        case VK_BACK: scroll_screen(-1); break;
        case VK_HOME: go_end(-1); break;
        case VK_END: go_end(1); break;
        case VK_ESCAPE: if (g.fullscreen) set_fullscreen(false); break;
        default:
            (void)ctrl;
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        g.count = 0;
        update_toolbar();
        return 0;
    }
    case WM_CHAR:
        if (char_key((WCHAR)wp)) { update_toolbar(); return 0; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT hr;
    if (g.header && shell::lhheader::frame_message(hwnd, msg, wp, lp, &hr, layout_chrome)) return hr;
    switch (msg) {
    case WM_SIZE:
        if (g.view) layout_chrome();
        return 0;
    case WM_SETFOCUS:
        if (g.view) SetFocus(g.view);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        paint_pane(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SETCURSOR:
        if ((HWND)wp == hwnd && LOWORD(lp) == HTCLIENT && !IsRectEmpty(&g.pane)) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hwnd, &p);
            if (p.x >= g.pane.right && p.x < g.pane.right + SPLITTER && p.y >= g.pane.top && p.y < g.pane.bottom) {
                SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_SIZEWE));
                return TRUE;
            }
        }
        break;
    case WM_LBUTTONDOWN: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        if (PtInRect(&g.pane_close, p)) { command(CMD_CONTENTS); return 0; }
        if (PtInRect(&g.pane_locate, p)) { command(CMD_LOCATE); return 0; }
        if (!IsRectEmpty(&g.pane) && p.x >= g.pane.right && p.x < g.pane.right + SPLITTER) {
            g.splitting = true;
            SetCapture(hwnd);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g.splitting) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            g.toc_w = std::max(PANE_MIN, std::min((int)(short)LOWORD(lp), (int)rc.right - PANE_MIN));
            layout_chrome();
        }
        return 0;
    case WM_LBUTTONUP:
        if (g.splitting) { g.splitting = false; ReleaseCapture(); }
        return 0;
    case WM_CAPTURECHANGED:
        g.splitting = false;
        return 0;
    case WM_INITMENUPOPUP:
        update_menu();
        return 0;
    case WM_DRAWITEM:
        if (wp == (WPARAM)ID_STATUS && ((DRAWITEMSTRUCT*)lp)->itemID == 1) { draw_nav((DRAWITEMSTRUCT*)lp); return TRUE; }
        if (wp == (WPARAM)ID_STATUS && ((DRAWITEMSTRUCT*)lp)->itemID == 2) { draw_layout_part((DRAWITEMSTRUCT*)lp); return TRUE; }
        break;
    case WM_COMMAND:
        if (lp == 0 || (HWND)lp == g.toolbar) { command(LOWORD(wp)); return 0; }
        break;
    case WM_MENUSELECT:
        if (g.rebar) menuband::on_menuselect(wp, lp);
        break;
    case WM_SYSCOMMAND:
        if (g.rebar && (wp & 0xfff0) == SC_KEYMENU && menuband::key_menu((WCHAR)lp)) return 0;   // Alt, Alt+F: the band
        break;
    case WM_ACTIVATE:
        if (g.rebar) menuband::on_activate(LOWORD(wp) != WA_INACTIVE);
        break;
    case WM_NOTIFY: {
        NMHDR* n = (NMHDR*)lp;
        if (g.rebar) {
            bool handled;
            LRESULT r = menuband::on_notify(n, &handled);
            if (handled) return r;
        }
        if (n->hwndFrom == g.toolbar && n->code == NM_CUSTOMDRAW && bar_drawn())
            return lhbar::custom_draw((NMTBCUSTOMDRAW*)lp, menuband::active(), band_checked);
        if (n->hwndFrom == doc->tree) {
            if (n->code == NM_CLICK) {   // a click on a row goes there, the row already selected or not
                TVHITTESTINFO hit = {};
                GetCursorPos(&hit.pt);
                ScreenToClient(doc->tree, &hit.pt);
                HTREEITEM h = (HTREEITEM)SendMessageW(doc->tree, TVM_HITTEST, 0, (LPARAM)&hit);
                if (h && (hit.flags & TVHT_ONITEM)) {
                    SendMessageW(doc->tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)h);
                    toc_go(h);
                    update_toolbar();
                }
                return 0;
            }
            if (n->code == TVN_SELCHANGEDW && ((NMTREEVIEWW*)lp)->action == TVC_BYKEYBOARD) {
                toc_go(((NMTREEVIEWW*)lp)->itemNew.hItem);
                update_toolbar();
                return 0;
            }
            if (n->code == TVN_KEYDOWN && ((NMTVKEYDOWN*)lp)->wVKey == VK_RETURN) {
                toc_go((HTREEITEM)SendMessageW(doc->tree, TVM_GETNEXTITEM, TVGN_CARET, 0));
                SetFocus(g.view);
                return 0;
            }
            // a double click on a row goes there twice and opens nothing (only the button and the keys expand: a long
            // outline stays as it was left); on the button it is the tree's
            if (n->code == NM_DBLCLK) {
                TVHITTESTINFO hit = {};
                GetCursorPos(&hit.pt);
                ScreenToClient(doc->tree, &hit.pt);
                SendMessageW(doc->tree, TVM_HITTEST, 0, (LPARAM)&hit);
                return (hit.flags & TVHT_ONITEM) ? TRUE : FALSE;
            }
            if (n->code == TVN_ITEMEXPANDEDW) {
                // a branch closed over the selection selects its row (the tree does, without a notification, after this
                // one): the selection read again once it has
                LPARAM e = ((NMTREEVIEWW*)lp)->itemNew.lParam;
                trace("toc %s %s", ((NMTREEVIEWW*)lp)->action == TVE_EXPAND ? "expanded" : "collapsed",
                      e >= 0 && (size_t)e < doc->toc.size() ? doc->toc[(size_t)e].title.c_str() : "?");
                PostMessageW(hwnd, WM_TOC_SYNC, 0, 0);
            }
        }
        if (n->code == TTN_GETDISPINFOW) {
            NMTTDISPINFOW* d = (NMTTDISPINFOW*)lp;
            static std::u16string tip;
            tip = W(tip_for((int)n->idFrom));
            d->lpszText = (LPWSTR)tip.c_str();
            return 0;
        }
        break;
    }
    case WM_ENGINE:
        if (g.active && (int)wp == g.active->id) {   // (another tab's events wait in its engine until it is activated)
            on_engine();
            update_toolbar();
        }
        return 0;
    case WM_TOC_SYNC:
        if (doc->tree) {
            TVITEMW it = {};
            it.mask = TVIF_PARAM;
            it.hItem = (HTREEITEM)SendMessageW(doc->tree, TVM_GETNEXTITEM, TVGN_CARET, 0);
            doc->toc_sel = it.hItem && SendMessageW(doc->tree, TVM_GETITEMW, 0, (LPARAM)&it) ? (int)it.lParam : -1;
            update_locate();
            trace_toc();
        }
        return 0;
    case WM_TIMER:
        if (wp > TIMER_RELOAD) {   // a tab's file written (its own timer: TIMER_RELOAD + its id)
            KillTimer(hwnd, wp);
            Doc* d = doc_by_id((int)(wp - TIMER_RELOAD));
            if (d) with_doc(d, [] {
                long long stamp = file_stamp(doc->path);
                if (doc->reload && doc->reload_tries > 0) reload_doc();   // a read that failed: again
                else if (stamp != -1 && stamp != doc->file_stamp) reload_doc();
            });
            return 0;
        }
        break;
    case WM_THEMECHANGED: case WM_SETTINGCHANGE: case WM_SYSCOLORCHANGE:
        if (msg == WM_THEMECHANGED) {
            lhbar::theme_changed();   // the theme's gradient, before a command bar is made for it
            if (g.toolbar_theme) { CloseThemeData(g.toolbar_theme); g.toolbar_theme = nullptr; }   // (opened again when drawn)
            sync_header();   // to or from a Longhorn theme
            if (g.rebar) menuband::fonts_changed();
        }
        apply_font();
        apply_md_font();
        layout_chrome();
        InvalidateRect(g.view, nullptr, FALSE);
        break;
    case WM_DROPFILES: {
        // the first file dropped in the active tab, the others in tabs of their own behind it
        HDROP drop = (HDROP)wp;
        WCHAR file[4096];
        UINT n = DragQueryFileW(drop, 0xffffffff, nullptr, 0);
        for (UINT i = 0; i < n; i++)
            if (DragQueryFileW(drop, i, file, sizeof file / sizeof file[0])) {
                if (i == 0) open_file(WuxUtf8(file));
                else open_tab(WuxUtf8(file), false);
            }
        DragFinish(drop);
        return 0;
    }
    case WM_CLOSE:
        save_state();
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void usage(FILE* f)
{
    fputs("usage: mupf [FILE...]\n"
          "  A PDF, XPS, EPUB, CBZ, FB2 or MOBI document, or a Markdown file (.md), drawn by mupdf; a Typst (.typ) or LaTeX (.tex)\n"
          "  source shown as the PDF that typst watch or latexmk -pvc makes of it, again on every save. The file is followed: a\n"
          "  write shows it again. Several files: a tab each, the first shown. MUPF_TRACE=1 prints what is opened, shown and\n"
          "  rendered on stdout.\n", f);
}

}   // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> args;
    bool opts = true;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (opts && a == "--") { opts = false; continue; }
        if (opts && (a == "--help" || a == "-h")) { usage(stdout); return 0; }
        if (opts && a.size() > 1 && a[0] == '-') { fprintf(stderr, "mupf: unknown option %s\n", a.c_str()); usage(stderr); return 2; }
        args.push_back(a);
    }
    g.trace = getenv("MUPF_TRACE") && *getenv("MUPF_TRACE") == '1';
    WuxInit();
    g.res = WuxLoadResources(mupf_res_start, (size_t)(mupf_res_end - mupf_res_start));
    g.accel = LoadAcceleratorsW(g.res, MAKEINTRESOURCEW(IDA_MAIN));
    g.menu = LoadMenuW(g.res, MAKEINTRESOURCEW(IDM_MAIN));
    g.active = doc = new_doc(nullptr);   // the first tab (load_state gives it the layout and zoom remembered)
    g.tabs.push_back(doc);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = wnd_proc;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_3DFACE + 1);
    wc.lpszClassName = L"mupf";
    RegisterClassW(&wc);
    WNDCLASSW vc = {};
    vc.lpfnWndProc = view_proc;
    vc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    vc.lpszClassName = L"mupf_view";
    RegisterClassW(&vc);

    int x, y, w, h;
    bool maxed;
    load_state(&x, &y, &w, &h, &maxed);
    g.wnd = CreateWindowExW(WS_EX_ACCEPTFILES, L"mupf", L"mupf", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, h, nullptr, g.menu,
                            nullptr, nullptr);
    if (!g.wnd) { fprintf(stderr, "mupf: no window\n"); return 1; }
    shell::set_window_icon_key(g.wnd, "pdf");
    make_toolbar(false);   // (sync_header puts it on the menu band's row under the Longhorn header)
    g.status = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, g.wnd,
                               (HMENU)(INT_PTR)ID_STATUS, nullptr, nullptr);
    status_base = (WNDPROC)SetWindowLongPtrW(g.status, GWLP_WNDPROC, (LONG_PTR)status_proc);
    g.view = CreateWindowExW(WS_EX_CLIENTEDGE, L"mupf_view", nullptr, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP,
                             0, 0, 10, 10, g.wnd, (HMENU)(INT_PTR)ID_VIEW, nullptr, nullptr);
    init_doc(doc);
    make_tabbar();
    g.errors = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY |
                               ES_AUTOVSCROLL | ES_AUTOHSCROLL, 0, 0, 10, 10, g.wnd, (HMENU)(INT_PTR)ID_ERRORS, nullptr, nullptr);
    SendMessageW(g.errors, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), FALSE);   // (typst's carets line up)
    apply_font();
    DragAcceptFiles(g.wnd, TRUE);
    apply_md_font();
    sync_header();
    layout_chrome();
    update_title();
    update_page_box();
    update_toolbar();
    ShowWindow(g.wnd, maxed ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    UpdateWindow(g.wnd);
    SetFocus(g.view);
    trace("mapped");
    // `mupf a.pdf b.pdf`: a tab each, the first shown
    for (size_t i = 0; i < args.size(); i++) {
        if (i == 0) open_file(args[0]);
        else open_tab(args[i], false);
    }

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        // a key ends the middle button's autoscroll and does nothing else (Firefox's), whatever has the focus and before the
        // accelerators see it; Shift, Ctrl and Alt alone do not (Alt's release alone would open the menu bar)
        if (g.autoscroll && (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) && m.wParam != VK_SHIFT &&
            m.wParam != VK_CONTROL && m.wParam != VK_MENU) {
            autoscroll_stop();
            continue;
        }
        // Alt+Left and Alt+Right (Back, Forward) go on to DefWindowProc as well, which then knows Alt was not pressed alone
        // and does not open the menu bar when it is released (an accelerator's key never reaches it)
        if (m.message == WM_SYSKEYDOWN && (m.wParam == VK_LEFT || m.wParam == VK_RIGHT) && (HIWORD(m.lParam) & KF_ALTDOWN))
            command(m.wParam == VK_LEFT ? CMD_BACK : CMD_FORWARD);
        // Alt+1 .. Alt+8 the tab of that number, Alt+9 the last (Firefox's on Linux): DefWindowProc sees the key too (Alt
        // not alone), but no WM_SYSCHAR is made of it (a menu mnemonic looked for, a beep)
        else if (m.message == WM_SYSKEYDOWN && m.wParam >= '1' && m.wParam <= '9' && (HIWORD(m.lParam) & KF_ALTDOWN) &&
                 GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_SHIFT) >= 0) {
            size_t n = g.tabs.size(), i = m.wParam == '9' ? n - 1 : (size_t)(m.wParam - '1');
            if (i < n) activate(g.tabs[i]);
            DispatchMessageW(&m);
            continue;
        } else if (TranslateAcceleratorW(g.wnd, g.accel, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    for (Doc* d : g.tabs) {
        with_doc(d, [] { stop_compile(); });   // (the compiler and its directory)
        delete d->eng;   // ends the thread, an abandoned render with it
        delete d->cache;
    }
    trace("exit");
    return 0;
}
