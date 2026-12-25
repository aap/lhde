// luximport: the Install Windows Files wizard (docs/USAGE.md "Installing Windows files"). XP's installers are Wizard97 property
// sheets: a welcome page with the watermark, interior pages under a header (title, subtitle), a page that shows progress, a
// completing page; this is one of them over lhde-import, which does all the work as a child process run as the user:
//   welcome      what the wizard is for, and what the Windows tree holds now (lhde-import --list --json)
//   task         install from a file | download lhde's free resources | see or remove what is installed
//   file         the file (Browse: the shell's Open dialog); Next runs lhde-import --inspect FILE --json
//   contents     a tree of what the file holds: a check box per source (or style), the themes it makes available or complete
//                under it (the resolver's verdict over the tree as it would be), its files by folder
//   progress     lhde-import with the chosen sources (--only), its '@progress' lines driving the bar, its log below
//   finish       the themes now available, and Display Properties' Appearance tab a click away
//   installed    the tree's sources and styles, with Remove (lhde-import --remove)
//   free         what the free pack gives; Next fetches it (lhde-import --fetch-free: its URL and sha256 checked)
// luximport writes nothing itself: the Windows tree is lhde-import's. It refuses to run as root.
//   luximport [FILE] [--installed | --free]
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <unistd.h>
#include "wux/wux.h"
#include "shell/shell.h"
#include "resource.h"
#include "native.h"

WUX_RESOURCES(luximport_res, "apps/luximport/luximport.res");

namespace {

HINSTANCE g_res;
HWND g_sheet;
HFONT g_title_font;
bool g_trace;
std::string g_tool, g_file;
int g_task = IDC_TASK_FILE, g_start = IDD_WELCOME;

enum Job { NONE, LIST, INSPECT, IMPORT, REMOVE };
nat::Child g_child;
Job g_job = NONE;
HWND g_job_page;

nat::Json g_list, g_list_before, g_report;
bool g_have_list, g_have_report;
int g_report_serial, g_tree_serial = -1;
std::string g_report_file, g_only, g_error;
bool g_import_started, g_import_ok;

void trace(const char* page)
{
    if (g_trace) { fprintf(stderr, "luximport: page %s\n", page); fflush(stderr); }
}

std::u16string W(const std::string& s) { return WuxWide(s); }
void set_text(HWND dlg, int id, const std::string& s) { SetDlgItemTextW(dlg, id, (LPCWSTR)W(s).c_str()); }
std::string get_text(HWND dlg, int id) { return WuxWindowText(GetDlgItem(dlg, id)); }
void buttons(DWORD f) { PostMessageW(g_sheet, PSM_SETWIZBUTTONS, 0, f); }
INT_PTR result(HWND dlg, LONG_PTR v) { SetWindowLongPtrW(dlg, DWLP_MSGRESULT, v); return TRUE; }

// ---------------------------------------------------------------- the child: one at a time
bool run(Job job, HWND page, const std::vector<std::string>& args, bool merge)
{
    nat::stop(g_child);
    std::vector<std::string> argv = { g_tool };
    argv.insert(argv.end(), args.begin(), args.end());
    std::string why;
    if (g_trace) { fprintf(stderr, "luximport: run"); for (auto& a : argv) fprintf(stderr, " %s", a.c_str()); fprintf(stderr, "\n"); }
    if (!nat::start(g_child, argv, merge, &why)) {
        MessageBoxW(g_sheet, (LPCWSTR)W("lhde-import could not start: " + why).c_str(), L"Install Windows Files", MB_ICONERROR);
        return false;
    }
    g_job = job;
    g_job_page = page;
    if (page) SetTimer(page, 1, 100, nullptr);
    return true;
}

std::string last_line(const std::string& s)
{
    size_t e = s.find_last_not_of("\n ");
    if (e == std::string::npos) return "";
    size_t b = s.rfind('\n', e);
    std::string l = s.substr(b == std::string::npos ? 0 : b + 1, e - (b == std::string::npos ? 0 : b + 1) + 1);
    if (l.rfind("lhde: ", 0) == 0) l = l.substr(6);
    return l;
}

void start_list(HWND page) { run(LIST, page, { "--list", "--json" }, false); }

bool take_list()
{
    std::string why;
    nat::Json j;
    if (g_child.status == 0 && nat::parse_json(g_child.obuf, j, &why)) { g_list = j; g_have_list = true; return true; }
    return false;
}

std::string theme_state(const nat::Json& t)
{
    std::string s = t["state"].str();
    if (s == "complete") return "complete";
    if (s == "unavailable") return "not available";
    std::string m;
    for (size_t i = 0; i < t["missing"].size(); i++) m += (m.empty() ? "" : ", ") + t["missing"][i][0].str();
    return m.empty() ? "incomplete" : "incomplete: no " + m;
}

int count_state(const nat::Json& themes, const char* st)
{
    int n = 0;
    for (size_t i = 0; i < themes.size(); i++) n += themes[i]["state"].str() == st;
    return n;
}

// ---------------------------------------------------------------- the exterior pages (welcome, completing)
// Wizard97 leaves an exterior page's background to the sheet (its subclass skips WM_ERASEBKGND, and the sheet paints the
// watermark and the white beside it); in wux a child window does not show its parent's painting, and a page shown after an
// interior page kept stale pixels: the page paints the same itself, the watermark at the left, white elsewhere.
HBITMAP g_watermark;

bool paint_exterior(HWND dlg)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(dlg, &ps);
    RECT r;
    GetClientRect(dlg, &r);
    FillRect(dc, &r, GetSysColorBrush(COLOR_WINDOW));
    BITMAP bm = {};
    if (g_watermark && GetObjectW(g_watermark, sizeof bm, &bm)) {
        HDC src = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(src, g_watermark);
        BitBlt(dc, 0, 0, std::min<int>(bm.bmWidth, 164), std::min<int>(bm.bmHeight, r.bottom), src, 0, 0, SRCCOPY);
        if (r.bottom > bm.bmHeight) {
            RECT f = { 0, bm.bmHeight, std::min<int>(bm.bmWidth, 164), r.bottom };
            HBRUSH b = CreateSolidBrush(GetPixel(src, 0, bm.bmHeight - 1));
            FillRect(dc, &f, b);
            DeleteObject(b);
        }
        SelectObject(src, old);
        DeleteDC(src);
    }
    EndPaint(dlg, &ps);
    return true;
}

// ---------------------------------------------------------------- welcome
void welcome_state(HWND dlg)
{
    if (!g_have_list) { set_text(dlg, IDC_WELCOME_STATE, "Looking at your Windows folder..."); return; }
    const nat::Json& L = g_list;
    std::string s;
    if (!L["windows_files"].truth() && !L["free"].truth())
        s = "Your Windows folder (" + L["windows"].str() + ") holds no files yet, so lhde draws its own plain look. lhde's free "
            "resources give the ReactOS themes; your own Windows files give the rest.";
    else
        s = "Your Windows folder holds " + std::to_string(L["sources"].size()) + " source" + (L["sources"].size() == 1 ? "" : "s") +
            (L["styles"].size() ? " and " + std::to_string(L["styles"].size()) + " style" + (L["styles"].size() == 1 ? "" : "s") : "") +
            "; " + std::to_string(count_state(L["themes"], "complete")) + " themes are complete, " +
            std::to_string(count_state(L["themes"], "incomplete")) + " more are available without some of their parts.";
    set_text(dlg, IDC_WELCOME_STATE, s);
}

INT_PTR CALLBACK welcome_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SendDlgItemMessageW(dlg, IDC_TITLE, WM_SETFONT, (WPARAM)g_title_font, FALSE);
        if (!g_have_list) start_list(dlg);
        welcome_state(dlg);
        return TRUE;
    case WM_PAINT: return paint_exterior(dlg);
    case WM_TIMER:
        if (g_job == LIST && g_job_page == dlg && nat::poll(g_child) && g_child.done) {
            KillTimer(dlg, 1); g_job = NONE;
            if (take_list() && !g_list_before.size()) g_list_before = g_list;
            welcome_state(dlg);
        }
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE: trace("welcome"); buttons(PSWIZB_NEXT); return result(dlg, 0);
        case PSN_WIZNEXT: return result(dlg, IDD_TASK);
        }
        break;
    }
    (void)wp;
    return FALSE;
}

// ---------------------------------------------------------------- task
void free_text(HWND dlg)
{
    std::string s = "ReactOS's shell files, fonts and visual styles and the free themes' photos, downloaded from lhde's release.";
    if (g_have_list && g_list["free"].truth()) s += " (Installed.)";
    else if (g_have_list && !g_list["windows_files"].truth()) s += " Recommended: you have no Windows files yet.";
    set_text(dlg, IDC_TASK_FREE_TEXT, s);
}

INT_PTR CALLBACK task_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        CheckRadioButton(dlg, IDC_TASK_FILE, IDC_TASK_LIST, g_task);
        return TRUE;
    case WM_COMMAND:
        if (HIWORD(wp) == BN_CLICKED && LOWORD(wp) >= IDC_TASK_FILE && LOWORD(wp) <= IDC_TASK_LIST) g_task = LOWORD(wp);
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE:
            trace("task"); free_text(dlg); CheckRadioButton(dlg, IDC_TASK_FILE, IDC_TASK_LIST, g_task);
            buttons(PSWIZB_BACK | PSWIZB_NEXT); return result(dlg, 0);
        case PSN_WIZBACK: return result(dlg, IDD_WELCOME);
        case PSN_WIZNEXT:
            for (int id = IDC_TASK_FILE; id <= IDC_TASK_LIST; id++) if (IsDlgButtonChecked(dlg, id)) g_task = id;
            return result(dlg, g_task == IDC_TASK_FILE ? IDD_FILE : g_task == IDC_TASK_FREE ? IDD_FREE : IDD_INSTALLED);
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------- file
void browse(HWND dlg)
{
    WCHAR file[2048] = {};
    std::u16string cur = W(get_text(dlg, IDC_FILE_PATH));
    if (cur.size() < 2047) memcpy(file, cur.c_str(), (cur.size() + 1) * sizeof(WCHAR));
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_sheet;
    ofn.lpstrFilter = L"Windows files (*.iso; *.wim; *.zip; *.msstyles; ...)\0*.iso;*.wim;*.zip;*.msstyles;*.tar.zst;*.tar.xz;*.rar;*.7z\0"
                      L"Disc images (*.iso; *.wim)\0*.iso;*.wim\0Resource packs (*.zip; *.tar.zst; *.tar.xz)\0*.zip;*.tar.zst;*.tar.xz\0"
                      L"Visual styles (*.msstyles)\0*.msstyles\0All files\0*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof file / sizeof file[0];
    ofn.lpstrTitle = L"Choose the Windows files";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) SetDlgItemTextW(dlg, IDC_FILE_PATH, file);
}

INT_PTR CALLBACK file_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        set_text(dlg, IDC_FILE_PATH, g_file);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_FILE_BROWSE) browse(dlg);
        return TRUE;
    case WM_TIMER:
        if (g_job == INSPECT && g_job_page == dlg && nat::poll(g_child) && g_child.done) {
            KillTimer(dlg, 1); g_job = NONE;
            std::string why;
            nat::Json j;
            if (g_child.status == 0 && nat::parse_json(g_child.obuf, j, &why)) {
                g_report = j; g_have_report = true; g_report_serial++; g_report_file = get_text(dlg, IDC_FILE_PATH);
                set_text(dlg, IDC_FILE_STATUS, "");
                PostMessageW(g_sheet, PSM_SETCURSELID, 0, IDD_CONTENTS);
            } else {
                std::string e = last_line(g_child.ebuf);
                set_text(dlg, IDC_FILE_STATUS, "The wizard cannot read this file: " + (e.empty() ? why : e));
                buttons(PSWIZB_BACK | PSWIZB_NEXT);
            }
        }
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE: trace("file"); buttons(PSWIZB_BACK | PSWIZB_NEXT); return result(dlg, 0);
        case PSN_WIZBACK: nat::stop(g_child); g_job = NONE; return result(dlg, IDD_TASK);
        case PSN_WIZNEXT: {
            std::string f = get_text(dlg, IDC_FILE_PATH);
            if (f.empty()) { set_text(dlg, IDC_FILE_STATUS, "Type a file's location, or click Browse."); return result(dlg, -1); }
            if (g_have_report && f == g_report_file) return result(dlg, IDD_CONTENTS);
            if (g_job == INSPECT) return result(dlg, -1);
            g_file = f;
            set_text(dlg, IDC_FILE_STATUS, "Looking at the file... (a disc image takes a minute or two: its files are read)");
            buttons(0);
            if (!run(INSPECT, dlg, { "--inspect", f, "--json" }, false)) buttons(PSWIZB_BACK | PSWIZB_NEXT);
            return result(dlg, -1);
        }
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------- contents
HTREEITEM tree_add(HWND tree, HTREEITEM parent, const std::string& text, int check, LPARAM data)
{
    std::u16string t = W(text);
    TVINSERTSTRUCTW is = {};
    is.hParent = parent;
    is.hInsertAfter = TVI_LAST;
    is.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_STATE;
    is.item.pszText = (LPWSTR)t.c_str();
    is.item.lParam = data;
    is.item.stateMask = TVIS_STATEIMAGEMASK;
    is.item.state = INDEXTOSTATEIMAGEMASK(check);   // 0: no check box (the lines under a source), 1 unchecked, 2 checked
    HTREEITEM h = (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&is);
    TVITEMW it = {};
    it.mask = TVIF_STATE; it.hItem = h; it.stateMask = TVIS_STATEIMAGEMASK; it.state = INDEXTOSTATEIMAGEMASK(check);
    SendMessageW(tree, TVM_SETITEMW, 0, (LPARAM)&it);
    return h;
}

// the check boxes: a state image list of our own (0 none, 1 unchecked, 2 checked) drawn by the visual style's Button
// CheckBox part on white, toggled here (TVS_CHECKBOXES would give every line under a source a box of its own)
void check_images(HWND tree)
{
    int sz = 13;
    HDC sdc = GetDC(nullptr), dc = CreateCompatibleDC(sdc);
    HBITMAP bm = CreateCompatibleBitmap(sdc, sz * 3, sz);
    HGDIOBJ old = SelectObject(dc, bm);
    RECT r = { 0, 0, sz * 3, sz };
    FillRect(dc, &r, (HBRUSH)(COLOR_WINDOW + 1));
    HTHEME th = OpenThemeData(nullptr, L"Button");   // not the tree's: OpenThemeData(hwnd) would become its window theme
    for (int i = 1; i <= 2; i++) {
        RECT c = { sz * i, 0, sz * i + sz, sz };
        if (th) DrawThemeBackground(th, dc, BP_CHECKBOX, i == 2 ? CBS_CHECKEDNORMAL : CBS_UNCHECKEDNORMAL, &c, nullptr);
        else DrawFrameControl(dc, &c, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (i == 2 ? DFCS_CHECKED : 0));
    }
    if (th) CloseThemeData(th);
    SelectObject(dc, old);
    HIMAGELIST il = ImageList_Create(sz, sz, ILC_COLOR24, 3, 0);
    ImageList_Add(il, bm, nullptr);
    DeleteObject(bm);
    DeleteDC(dc);
    ReleaseDC(nullptr, sdc);
    SendMessageW(tree, TVM_SETIMAGELIST, TVSIL_STATE, (LPARAM)il);
}

void toggle(HWND tree, HTREEITEM h)
{
    UINT st = (UINT)SendMessageW(tree, TVM_GETITEMSTATE, (WPARAM)h, TVIS_STATEIMAGEMASK) >> 12;
    if (!st) return;
    TVITEMW it = {};
    it.mask = TVIF_STATE; it.hItem = h; it.stateMask = TVIS_STATEIMAGEMASK; it.state = INDEXTOSTATEIMAGEMASK(st == 2 ? 1 : 2);
    SendMessageW(tree, TVM_SETITEMW, 0, (LPARAM)&it);
}

bool checked(HWND tree, HTREEITEM h)
{
    return ((SendMessageW(tree, TVM_GETITEMSTATE, (WPARAM)h, TVIS_STATEIMAGEMASK) & TVIS_STATEIMAGEMASK) >> 12) == 2;
}

void fill_tree(HWND dlg)
{
    HWND tree = GetDlgItem(dlg, IDC_TREE);
    SendMessageW(tree, TVM_DELETEITEM, 0, (LPARAM)TVI_ROOT);
    const nat::Json& S = g_report["sources"];
    for (size_t i = 0; i < S.size(); i++) {
        const nat::Json& s = S[i];
        bool inst = s["installed"].truth();
        std::string t = (s["kind"].str() == "style" ? "Visual style " + s["name"].str() : s["id"].str()) + ": " + s["title"].str() +
                        "  (" + std::to_string(s["files"].num()) + " files, " + nat::human(s["bytes"].num()) + ")" +
                        (inst ? "  already installed" : "");
        HTREEITEM h = tree_add(tree, TVI_ROOT, t, inst ? 1 : 2, (LPARAM)i);
        if (s["kind"].str() == "style") {
            std::string c;
            for (size_t k = 0; k < s["colours"].size(); k++) c += (c.empty() ? "" : ", ") + s["colours"][k].str();
            std::string z;
            for (size_t k = 0; k < s["sizes"].size(); k++) z += (z.empty() ? "" : ", ") + s["sizes"][k].str();
            tree_add(tree, h, "Colour schemes: " + (c.empty() ? "-" : c) + "; sizes: " + (z.empty() ? "-" : z), 0, -1);
            if (!s["conflict"].str().empty())
                tree_add(tree, h, "A style " + s["conflict"].str() + " is installed already: this one becomes " + s["name"].str(), 0, -1);
        } else if (s["build"].str() != "local") {
            tree_add(tree, h, "Build: " + s["build"].str(), 0, -1);
        }
        const nat::Json& th = s["themes"];
        for (size_t k = 0; k < th.size(); k++)
            tree_add(tree, h, "Theme " + th[k]["title"].str() + ": " + theme_state(th[k]), 0, -1);
        if (!th.size() && !inst) tree_add(tree, h, "No theme needs it (its files are kept for the others)", 0, -1);
        std::string d;
        for (const auto& kv : s["dirs"].o) d += (d.empty() ? "" : ", ") + kv.first + "/ " + std::to_string(kv.second[0].num());
        tree_add(tree, h, "Files: " + d + "; new: " + std::to_string(s["new_files"].num()) + " (" + nat::human(s["new_bytes"].num()) + ")", 0, -1);
        if (th.size()) SendMessageW(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)h);
    }
    HTREEITEM first = (HTREEITEM)SendMessageW(tree, TVM_GETNEXTITEM, TVGN_ROOT, 0);
    if (first) SendMessageW(tree, TVM_SELECTITEM, TVGN_FIRSTVISIBLE, (LPARAM)first);
}

void summarize(HWND dlg)
{
    HWND tree = GetDlgItem(dlg, IDC_TREE);
    long long files = 0, bytes = 0, nb = 0;
    std::vector<std::string> themes;
    g_only.clear();
    int n = 0, all = 0;
    for (HTREEITEM h = (HTREEITEM)SendMessageW(tree, TVM_GETNEXTITEM, TVGN_ROOT, 0); h;
         h = (HTREEITEM)SendMessageW(tree, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)h)) {
        TVITEMW it = {}; it.mask = TVIF_PARAM; it.hItem = h;
        SendMessageW(tree, TVM_GETITEMW, 0, (LPARAM)&it);
        const nat::Json& s = g_report["sources"][(size_t)it.lParam];
        all++;
        if (!checked(tree, h)) continue;
        n++;
        files += s["files"].num(); bytes += s["bytes"].num(); nb += s["new_bytes"].num();
        std::string id = s["kind"].str() == "style" ? s["name"].str() : s["id"].str();
        g_only += (g_only.empty() ? "" : ",") + id;
        for (size_t k = 0; k < s["themes"].size(); k++) {
            std::string t = s["themes"][k]["title"].str();
            bool dup = false;
            for (auto& x : themes) dup |= x == t;
            if (!dup) themes.push_back(t);
        }
    }
    if (n == all) g_only.clear();   // everything: no --only
    std::string s;
    if (!n) s = "Nothing is selected.";
    else {
        s = "Selected: " + std::to_string(files) + " files, " + nat::human(bytes) + " (new to your Windows folder: " + nat::human(nb) + ").";
        if (!themes.empty()) {
            s += " " + std::to_string(themes.size()) + " theme" + (themes.size() == 1 ? "" : "s") + " made available or more complete: ";
            size_t shown = std::min<size_t>(themes.size(), 6);   // the rest counted: the label has three lines
            for (size_t i = 0; i < shown; i++) s += (i ? ", " : "") + themes[i];
            s += shown < themes.size() ? " and " + std::to_string(themes.size() - shown) + " more." : ".";
        }
    }
    set_text(dlg, IDC_CONTENTS_SUM, s);
    buttons(PSWIZB_BACK | (n ? PSWIZB_NEXT : 0));
}

INT_PTR CALLBACK contents_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: check_images(GetDlgItem(dlg, IDC_TREE)); return TRUE;
    case WM_APP: summarize(dlg); return TRUE;
    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)lp;
        HWND tree = GetDlgItem(dlg, IDC_TREE);
        if (nm->idFrom == IDC_TREE && nm->code == NM_CLICK) {   // a click on a check box
            TVHITTESTINFO ht = {};
            DWORD pos = GetMessagePos();
            ht.pt.x = (short)LOWORD(pos); ht.pt.y = (short)HIWORD(pos);
            ScreenToClient(tree, &ht.pt);
            HTREEITEM h = (HTREEITEM)SendMessageW(tree, TVM_HITTEST, 0, (LPARAM)&ht);
            if (h && (ht.flags & TVHT_ONITEMSTATEICON)) { toggle(tree, h); PostMessageW(dlg, WM_APP, 0, 0); }
            return FALSE;
        }
        if (nm->idFrom == IDC_TREE && nm->code == TVN_KEYDOWN && ((NMTVKEYDOWN*)lp)->wVKey == VK_SPACE) {
            HTREEITEM h = (HTREEITEM)SendMessageW(tree, TVM_GETNEXTITEM, TVGN_CARET, 0);
            if (h) { toggle(tree, h); PostMessageW(dlg, WM_APP, 0, 0); }
            return result(dlg, 1);
        }
        switch (nm->code) {
        case PSN_SETACTIVE:
            trace("contents");
            if (g_tree_serial != g_report_serial) { fill_tree(dlg); g_tree_serial = g_report_serial; }
            g_import_started = false;
            summarize(dlg);
            PostMessageW(dlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(dlg, IDC_TREE), TRUE);   // the tree has the focus, as XP's first control
            return result(dlg, 0);
        case PSN_WIZBACK: return result(dlg, IDD_FILE);
        case PSN_WIZNEXT: summarize(dlg); return result(dlg, IDD_PROGRESS);
        }
        break;
    }
    }
    (void)wp;
    return FALSE;
}

// ---------------------------------------------------------------- progress
std::vector<std::string> import_args()
{
    std::vector<std::string> a;
    if (g_task == IDC_TASK_FREE) return std::vector<std::string>{ "--fetch-free", "--progress" };
    std::string k = g_report["kind"].str(), f = g_report["file"].str();
    if (k == "style") {
        a = { "--style", f, "--name", g_report["sources"][0]["name"].str() };
    } else if (k == "styles") {
        a = { "--styles", f };
        if (!g_only.empty()) { a.push_back("--only"); a.push_back(g_only); }
    } else if (k == "pack") {
        a = { "--pack", f };
        if (!g_only.empty()) { a.push_back("--only"); a.push_back(g_only); }
    } else {
        a = { "--" + k, f };   // iso, wim, dir: the one source detected
        if (!g_report["detected"].str().empty()) { a.push_back("--source"); a.push_back(g_report["detected"].str()); }
    }
    a.push_back("--progress");
    return a;
}

void log_line(HWND dlg, const std::string& l)
{
    HWND e = GetDlgItem(dlg, IDC_PROG_LOG);
    std::u16string t = W(l + "\r\n");
    int n = GetWindowTextLengthW(e);
    SendMessageW(e, EM_SETSEL, n, n);
    SendMessageW(e, EM_REPLACESEL, FALSE, (LPARAM)t.c_str());
}

void progress_lines(HWND dlg)
{
    size_t nl;
    while ((nl = g_child.obuf.find('\n')) != std::string::npos) {
        std::string l = g_child.obuf.substr(0, nl);
        g_child.obuf.erase(0, nl + 1);
        long long d = 0, t = 0;
        char what[512] = "";
        if (l.rfind("@progress ", 0) == 0) {
            sscanf(l.c_str() + 10, "%lld %lld %511[^\n]", &d, &t, what);
            if (t > 0) {
                SendDlgItemMessageW(dlg, IDC_PROG_BAR, PBM_SETRANGE32, 0, (LPARAM)(t > 0x7fffffff ? 0x7fffffff : t));
                SendDlgItemMessageW(dlg, IDC_PROG_BAR, PBM_SETPOS, (WPARAM)d, 0);
            }
            std::string w = what;
            set_text(dlg, IDC_PROG_STATUS, w.rfind("downloading", 0) == 0 ? "Downloading... " + nat::human(d) + (t ? " of " + nat::human(t) : "") :
                                           w.rfind("reading", 0) == 0 || w.rfind("unpacking", 0) == 0 ? "Reading " + w.substr(w.find(' ') + 1) + "..." :
                                           w.find('/') != std::string::npos && w.find('.') == std::string::npos ? "Making " + w + "..." :
                                           "Copying " + w + "...");
        } else if (l.rfind("@error ", 0) == 0) {
            g_error = l.substr(7);
        } else {
            log_line(dlg, l);
        }
    }
}

INT_PTR CALLBACK progress_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (g_job == IMPORT && g_job_page == dlg && nat::poll(g_child)) {
            progress_lines(dlg);
            if (!g_child.done) return TRUE;
            if (!g_child.obuf.empty()) { g_child.obuf += "\n"; progress_lines(dlg); }
            KillTimer(dlg, 1); g_job = NONE;
            g_import_ok = g_child.status == 0;
            if (g_import_ok) {
                SendDlgItemMessageW(dlg, IDC_PROG_BAR, PBM_SETRANGE32, 0, 1);
                SendDlgItemMessageW(dlg, IDC_PROG_BAR, PBM_SETPOS, 1, 0);
                set_text(dlg, IDC_PROG_STATUS, "The files are installed.");
                buttons(PSWIZB_NEXT);
                PostMessageW(g_sheet, PSM_PRESSBUTTON, PSBTN_NEXT, 0);   // XP's installers go on to the last page by themselves
            } else {
                std::string e = !g_error.empty() ? g_error : last_line(GetWindowTextLengthW(GetDlgItem(dlg, IDC_PROG_LOG)) ?
                                                                       WuxWindowText(GetDlgItem(dlg, IDC_PROG_LOG)) : "");
                set_text(dlg, IDC_PROG_STATUS, g_error.empty() ? "Not installed: " + e : std::string("Not installed: see below."));
                if (!g_error.empty()) {
                    log_line(dlg, "");
                    log_line(dlg, g_error);
                    MessageBoxW(g_sheet, (LPCWSTR)W(g_error).c_str(), L"Install Windows Files", MB_ICONINFORMATION);
                }
                buttons(PSWIZB_BACK);
            }
        }
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE:
            trace("progress");
            if (!g_import_started) {
                g_import_started = true; g_import_ok = false; g_error.clear();
                SetDlgItemTextW(dlg, IDC_PROG_LOG, L"");
                SendDlgItemMessageW(dlg, IDC_PROG_BAR, PBM_SETPOS, 0, 0);
                set_text(dlg, IDC_PROG_STATUS, g_task == IDC_TASK_FREE ? "Downloading the free pack..." : "Starting...");
                buttons(0);
                if (g_have_list) g_list_before = g_list;
                if (!run(IMPORT, dlg, import_args(), true)) buttons(PSWIZB_BACK);
            }
            return result(dlg, 0);
        case PSN_WIZBACK:
            nat::stop(g_child); g_job = NONE; g_import_started = false;
            return result(dlg, g_task == IDC_TASK_FREE ? IDD_FREE : IDD_CONTENTS);
        case PSN_WIZNEXT: return result(dlg, g_import_ok ? IDD_FINISH : -1);
        }
        break;
    }
    (void)wp;
    return FALSE;
}

// ---------------------------------------------------------------- finish
void finish_fill(HWND dlg)
{
    HWND lb = GetDlgItem(dlg, IDC_FIN_THEMES);
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    const nat::Json& T = g_list["themes"];
    int n = 0;
    for (size_t i = 0; i < T.size(); i++) {
        if (T[i]["state"].str() == "unavailable") continue;
        std::string before;
        for (size_t k = 0; k < g_list_before["themes"].size(); k++)
            if (g_list_before["themes"][k]["name"].str() == T[i]["name"].str()) before = g_list_before["themes"][k]["state"].str();
        bool fresh = before != T[i]["state"].str();
        std::u16string t = W(T[i]["title"].str() + "  (" + theme_state(T[i]) + ")" + (fresh ? "  new" : ""));
        SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)t.c_str());
        n++;
    }
    set_text(dlg, IDC_FIN_TEXT, "The files are in your Windows folder, " + g_list["windows"].str() + ". These themes are available now "
             "(Display Properties lists them on its Appearance tab):");
    if (g_trace) fprintf(stderr, "luximport: finished, %d themes available\n", n);
}

INT_PTR CALLBACK finish_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SendDlgItemMessageW(dlg, IDC_TITLE, WM_SETFONT, (WPARAM)g_title_font, FALSE);
        return TRUE;
    case WM_PAINT: return paint_exterior(dlg);
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_FIN_DISPLAY) {
            std::string err;
            if (!shell::spawn({ nat::find_tool(shell::exe_dir(), "flxp-settings"), "--tab", "appearance" }, shell::home_dir(), &err))
                MessageBoxW(g_sheet, (LPCWSTR)W("Display Properties could not start: " + err).c_str(), L"Install Windows Files", MB_ICONERROR);
        }
        return TRUE;
    case WM_TIMER:
        if (g_job == LIST && g_job_page == dlg && nat::poll(g_child) && g_child.done) {
            KillTimer(dlg, 1); g_job = NONE;
            take_list();
            finish_fill(dlg);
        }
        return TRUE;
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE:
            trace("finish");
            buttons(PSWIZB_FINISH);
            set_text(dlg, IDC_FIN_TEXT, "Looking at your Windows folder...");
            start_list(dlg);
            return result(dlg, 0);
        case PSN_WIZBACK: return result(dlg, -1);
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------- installed
struct Row { std::string id, name, build, title; long long bytes; };
std::vector<Row> g_rows;

void lv_col(HWND lv, int i, const char16_t* name, int w)
{
    LVCOLUMNW c = {};
    c.mask = LVCF_TEXT | LVCF_WIDTH;
    c.pszText = (LPWSTR)name;
    c.cx = w;
    SendMessageW(lv, LVM_INSERTCOLUMNW, i, (LPARAM)&c);
}

void lv_set(HWND lv, int row, int col, const std::string& s)
{
    std::u16string t = W(s);
    LVITEMW it = {};
    it.iSubItem = col;
    it.pszText = (LPWSTR)t.c_str();
    if (col == 0) { it.mask = LVIF_TEXT; it.iItem = row; SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it); }
    else SendMessageW(lv, LVM_SETITEMTEXTW, row, (LPARAM)&it);
}

void installed_fill(HWND dlg)
{
    HWND lv = GetDlgItem(dlg, IDC_INST_LIST);
    SendMessageW(lv, LVM_DELETEALLITEMS, 0, 0);
    g_rows.clear();
    const nat::Json& L = g_list;
    for (size_t i = 0; i < L["sources"].size(); i++) {
        const nat::Json& s = L["sources"][i];
        g_rows.push_back({ s["id"].str(), s["id"].str(), s["build"].str(), s["title"].str(), s["bytes"].num() });
    }
    for (size_t i = 0; i < L["styles"].size(); i++) {
        const nat::Json& s = L["styles"][i];
        g_rows.push_back({ s["id"].str(), s["name"].str(), "style", s["title"].str(), s["bytes"].num() });
    }
    for (size_t i = 0; i < g_rows.size(); i++) {
        lv_set(lv, (int)i, 0, g_rows[i].name);
        lv_set(lv, (int)i, 1, g_rows[i].build);
        lv_set(lv, (int)i, 2, nat::human(g_rows[i].bytes));
        lv_set(lv, (int)i, 3, g_rows[i].title);
    }
    set_text(dlg, IDC_INST_SUM, g_rows.empty() ? "Your Windows folder (" + L["windows"].str() + ") is empty." :
             "Windows folder: " + L["windows"].str() + ". Themes: " + std::to_string(count_state(L["themes"], "complete")) + " complete, " +
             std::to_string(count_state(L["themes"], "incomplete")) + " incomplete.");
    EnableWindow(GetDlgItem(dlg, IDC_INST_REMOVE), FALSE);
}

INT_PTR CALLBACK installed_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        HWND lv = GetDlgItem(dlg, IDC_INST_LIST);
        SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
        lv_col(lv, 0, u"Name", 80); lv_col(lv, 1, u"Build", 52); lv_col(lv, 2, u"Size", 58); lv_col(lv, 3, u"Description", 300);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_INST_REMOVE) {
            int sel = (int)SendDlgItemMessageW(dlg, IDC_INST_LIST, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
            if (sel < 0 || sel >= (int)g_rows.size()) return TRUE;
            const Row& r = g_rows[sel];
            std::string q = "Remove " + r.name + " (" + r.title + ") from your Windows folder?\n\nThe themes that use it lose what it "
                            "gave them; you can install it again from its file.";
            if (MessageBoxW(g_sheet, (LPCWSTR)W(q).c_str(), L"Remove Windows Files", MB_YESNO | MB_ICONQUESTION) != IDYES) return TRUE;
            set_text(dlg, IDC_INST_SUM, "Removing " + r.name + "...");
            EnableWindow(GetDlgItem(dlg, IDC_INST_REMOVE), FALSE);
            run(REMOVE, dlg, { "--remove", r.id }, false);
        }
        return TRUE;
    case WM_TIMER:
        if (g_job_page == dlg && (g_job == LIST || g_job == REMOVE) && nat::poll(g_child) && g_child.done) {
            KillTimer(dlg, 1);
            Job j = g_job;
            g_job = NONE;
            if (j == REMOVE) {
                if (g_child.status) MessageBoxW(g_sheet, (LPCWSTR)W("Not removed: " + last_line(g_child.ebuf)).c_str(), L"Remove Windows Files", MB_ICONERROR);
                start_list(dlg);
            } else {
                take_list();
                installed_fill(dlg);
            }
        }
        return TRUE;
    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)lp;
        if (nm->idFrom == IDC_INST_LIST && nm->code == LVN_ITEMCHANGED)
            EnableWindow(GetDlgItem(dlg, IDC_INST_REMOVE),
                         SendDlgItemMessageW(dlg, IDC_INST_LIST, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED) >= 0 && g_job == NONE);
        switch (nm->code) {
        case PSN_SETACTIVE:
            trace("installed");
            buttons(PSWIZB_BACK | PSWIZB_FINISH);
            if (g_have_list) installed_fill(dlg);
            if (g_job == NONE) start_list(dlg);
            return result(dlg, 0);
        case PSN_WIZBACK: return result(dlg, IDD_TASK);
        case PSN_WIZFINISH: trace("installed: finish"); break;
        case PSN_RESET: trace("installed: reset"); break;
        }
        break;
    }
    }
    return FALSE;
}

// ---------------------------------------------------------------- free
INT_PTR CALLBACK free_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_NOTIFY:
        switch (((NMHDR*)lp)->code) {
        case PSN_SETACTIVE: {
            trace("free");
            const nat::Json& c = g_list["free_pack"];
            std::string s = "lhde's free resources are a pack of free files, no Microsoft files among them:\n\n"
                "- ReactOS " + (c["reactos"].str().empty() ? std::string("0.4.16") : c["reactos"].str()) + "'s shell files (GPL): the "
                "icons and toolbar art the Explorer draws, and its fonts, which have the measures of Tahoma, Verdana and the rest;\n"
                "- four visual styles: ReactOS's Lunar, Lautus, Mizu and Modern;\n"
                "- the photos the free themes show as wallpaper (Pexels, free to use).\n\n"
                "With them the ReactOS themes are complete. The pack (" + (c["name"].str().empty() ? std::string("?") : c["name"].str()) +
                ".zip) is downloaded from\n" + c["url"].str() + "\nand checked against its published checksum before it is installed.";
            if (g_list["free"].truth()) s += "\n\nThey are installed already; Next downloads and installs them again.";
            else s += "\n\nClick Next to download and install it.";
            set_text(dlg, IDC_FREE_TEXT, s);
            buttons(PSWIZB_BACK | PSWIZB_NEXT);
            return result(dlg, 0);
        }
        case PSN_WIZBACK: return result(dlg, IDD_TASK);
        case PSN_WIZNEXT: return result(dlg, IDD_PROGRESS);
        }
        break;
    }
    (void)wp;
    return FALSE;
}

// ---------------------------------------------------------------- the sheet
int CALLBACK sheet_callback(HWND hwnd, UINT msg, LPARAM)
{
    if (msg == PSCB_INITIALIZED) {
        g_sheet = hwnd;
        if (g_start != IDD_WELCOME) PostMessageW(hwnd, PSM_SETCURSELID, 0, g_start);
    }
    return 0;
}

// the header's picture area, white as XP's headers are (Wizard97 paints the header white only around a bitmap; lhde has no
// picture of its own for it)
HBITMAP header_bitmap()
{
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 49;
    bi.bmiHeader.biHeight = -49;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (b && bits) memset(bits, 0xff, 49 * 49 * 4);
    return b;
}

// the watermark: lhde's own, a soft vertical blue gradient with a lighter band (taste: XP's wizards have pictures, which are
// Microsoft's and stay out); 164 x 314 px, the size Wizard97 truncates to
HBITMAP watermark()
{
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 164;
    bi.bmiHeader.biHeight = -314;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!b || !bits) return b;
    unsigned* p = (unsigned*)bits;
    for (int y = 0; y < 314; y++)
        for (int x = 0; x < 164; x++) {
            double t = y / 313.0, u = x / 163.0;
            double band = 1.0 - std::min(1.0, std::abs((y - 210) - (x - 82) * 0.6) / 70.0);
            int r = (int)(40 + 50 * t + 60 * band * (1 - u * 0.3)), g = (int)(90 + 60 * t + 70 * band), bl = (int)(190 + 40 * t + 25 * band);
            p[y * 164 + x] = (unsigned)(std::min(r, 255) << 16 | std::min(g, 255) << 8 | std::min(bl, 255));
        }
    return b;
}

void usage(FILE* f)
{
    fputs("usage: luximport [FILE] [--installed | --free]\n"
          "The Install Windows Files wizard: what FILE (a disc image, a WIM, a Windows folder, a resource pack, a visual style,\n"
          "a zip of styles) holds, then lhde-import with the parts you choose; --installed: what the Windows folder holds, with\n"
          "Remove; --free: download lhde's free resources.\n", f);
}

} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--installed") { g_task = IDC_TASK_LIST; g_start = IDD_INSTALLED; }
        else if (a == "--free") { g_task = IDC_TASK_FREE; g_start = IDD_FREE; }
        else if (a == "-h" || a == "--help") { usage(stdout); return 0; }
        else if (!a.empty() && a[0] != '-') { g_file = a; g_start = IDD_FILE; }
        else { usage(stderr); return 2; }
    }
    if (nat::is_root()) {
        fprintf(stderr, "luximport: not as root: the Windows files are installed into your own Windows folder\n");
        return 1;
    }
    g_trace = getenv("LUXIMPORT_TRACE") && *getenv("LUXIMPORT_TRACE");
    WuxInit();
    g_res = WuxLoadResources(luximport_res_start, (size_t)(luximport_res_end - luximport_res_start));
    g_tool = nat::find_tool(shell::exe_dir(), "lhde-import");
    if (g_start != IDD_WELCOME) {
        start_list(nullptr);   // the list the pages read; synchronous here (a page opened directly needs it)
        while (!g_child.done) { nat::poll(g_child); usleep(20000); }
        g_job = NONE;
        if (take_list()) g_list_before = g_list;
    }
    HDC dc = GetDC(nullptr);
    g_title_font = CreateFontW(-MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Verdana");
    ReleaseDC(nullptr, dc);

    struct { int id; DLGPROC proc; const char16_t *title, *sub; } defs[] = {
        { IDD_WELCOME, welcome_proc, nullptr, nullptr },
        { IDD_TASK, task_proc, u"What do you want to do?", u"Install files, download the free resources, or see what is installed." },
        { IDD_FILE, file_proc, u"Choose the Windows files", u"Where are the files you want to install?" },
        { IDD_CONTENTS, contents_proc, u"What the file holds", u"Select what to install. Under each part: the themes it makes available or more complete, with everything selected." },
        { IDD_PROGRESS, progress_proc, u"Installing", u"Please wait while the wizard copies the files and makes what lhde derives from them." },
        { IDD_FINISH, finish_proc, nullptr, nullptr },
        { IDD_INSTALLED, installed_proc, u"Installed Windows files", u"The sources and visual styles in your Windows folder. Select one to remove it." },
        { IDD_FREE, free_proc, u"lhde's free resources", u"Free files that complete the ReactOS themes, without a Windows disc." },
    };
    const int N = sizeof defs / sizeof defs[0];
    PROPSHEETPAGEW pg[N] = {};
    for (int i = 0; i < N; i++) {
        pg[i].dwSize = sizeof pg[i];
        pg[i].hInstance = g_res;
        pg[i].pszTemplate = MAKEINTRESOURCEW(defs[i].id);
        pg[i].pfnDlgProc = defs[i].proc;
        if (defs[i].title) {
            pg[i].dwFlags = PSP_USEHEADERTITLE | PSP_USEHEADERSUBTITLE;
            pg[i].pszHeaderTitle = (LPCWSTR)defs[i].title;
            pg[i].pszHeaderSubTitle = (LPCWSTR)defs[i].sub;
        } else pg[i].dwFlags = PSP_HIDEHEADER;
    }
    PROPSHEETHEADERW psh = {};
    psh.dwSize = sizeof psh;
    psh.dwFlags = PSH_PROPSHEETPAGE | PSH_WIZARD97_NEW | PSH_WATERMARK | PSH_USEHBMWATERMARK | PSH_HEADER | PSH_USEHBMHEADER | PSH_USECALLBACK | PSH_NOCONTEXTHELP;
    psh.hInstance = g_res;
    psh.pszCaption = L"Install Windows Files";
    psh.nPages = N;
    psh.ppsp = pg;
    psh.hbmWatermark = g_watermark = watermark();
    psh.hbmHeader = header_bitmap();
    psh.pfnCallback = sheet_callback;
    PropertySheetW(&psh);
    nat::stop(g_child);   // Cancel during a run: lhde-import and what it started end with the wizard
    return 0;
}
