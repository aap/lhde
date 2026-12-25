// The vendored list view's tile view and hidden labels (listview.c, flxp:):
// LV_VIEW_TILE over the icon layout, LVM_SET/GETTILEVIEWINFO's lines,
// LVM_SET/GETTILEINFO with subitems beyond the columns, the rectangles of a
// tile, LVS_EX_HIDELABELS, XP's tiles (a label margin: comctl32 6.0's layout,
// autosized), Shift+click's range and Ctrl+Shift+click's block. Needs a display (make check runs it under Xvfb).
#include <stdio.h>
#include <string.h>
#include "w32/w32.h"
#include "w32/user.h"
extern "C" {
#include "commctrl.h"
}

static int fails, checks;
static void check(const char* what, long want, long got)
{
    checks++;
    if (want == got) return;
    fails++;
    printf("FAIL %s: expected %ld got %ld\n", what, want, got);
}

int main()
{
    w32::init();
    HWND top = CreateWindowExW(0, L"Static", L"lvtiles", WS_OVERLAPPEDWINDOW, 0, 0, 640, 480, nullptr, nullptr, nullptr, nullptr);
    HWND lv = CreateWindowExW(0, WC_LISTVIEWW, nullptr, WS_CHILD | WS_VISIBLE | LVS_ICON, 0, 0, 600, 400, top, nullptr, nullptr, nullptr);
    HIMAGELIST il = ImageList_Create(48, 48, ILC_COLOR32, 4, 4);
    SendMessageW(lv, LVM_SETIMAGELIST, LVSIL_NORMAL, (LPARAM)il);
    LVCOLUMNW c = {};
    c.mask = LVCF_TEXT | LVCF_WIDTH; c.cx = 100; c.pszText = (LPWSTR)L"Name";
    SendMessageW(lv, LVM_INSERTCOLUMNW, 0, (LPARAM)&c);
    for (int i = 0; i < 3; i++) {
        LVITEMW it = {};
        it.mask = LVIF_TEXT; it.iItem = i; it.pszText = (LPWSTR)(i == 0 ? L"alpha" : i == 1 ? L"beta" : L"gamma");
        SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    }

    // the tile view: the icon layout, LVM_GETVIEW says tiles; a style change ends it
    check("set tile view", 1, (long)SendMessageW(lv, LVM_SETVIEW, LV_VIEW_TILE, 0));
    check("get tile view", LV_VIEW_TILE, (long)SendMessageW(lv, LVM_GETVIEW, 0, 0));
    SendMessageW(lv, LVM_SETICONSPACING, 0, MAKELPARAM(218, 56));
    SendMessageW(lv, LVM_ARRANGE, LVA_DEFAULT, 0);

    // lines: subitems beyond the one column, two of three shown
    LVTILEVIEWINFO tvi = {};
    tvi.cbSize = sizeof tvi; tvi.dwMask = LVTVIM_COLUMNS; tvi.cLines = 2;
    check("set tile view info", 1, (long)SendMessageW(lv, LVM_SETTILEVIEWINFO, 0, (LPARAM)&tvi));
    LVTILEVIEWINFO got = {};
    got.cbSize = sizeof got;
    SendMessageW(lv, LVM_GETTILEVIEWINFO, 0, (LPARAM)&got);
    check("tile lines", 2, got.cLines);
    check("tile width", 218, got.sizeTile.cx);
    const wchar_t* texts[3] = { L"Type: File Folder", L"", L"Size: 1 KB" };
    for (int k = 0; k < 3; k++) {
        LVITEMW sub = {};
        sub.mask = LVIF_TEXT; sub.iItem = 0; sub.iSubItem = 8 + k; sub.pszText = (LPWSTR)texts[k];
        check("subitem beyond the columns", 1, (long)SendMessageW(lv, LVM_SETITEMW, 0, (LPARAM)&sub));
    }
    LVITEMW too_far = {};
    too_far.mask = LVIF_TEXT; too_far.iItem = 0; too_far.iSubItem = 40; too_far.pszText = (LPWSTR)L"x";
    check("subitem 40 refused", 0, (long)SendMessageW(lv, LVM_SETITEMW, 0, (LPARAM)&too_far));
    UINT cols[3] = { 8, 9, 10 };
    LVTILEINFO ti = {};
    ti.cbSize = sizeof ti; ti.iItem = 0; ti.cColumns = 3; ti.puColumns = cols;
    check("set tile info", 1, (long)SendMessageW(lv, LVM_SETTILEINFO, 0, (LPARAM)&ti));
    UINT back[4] = {};
    LVTILEINFO tb = {};
    tb.cbSize = sizeof tb; tb.iItem = 0; tb.cColumns = 4; tb.puColumns = back;
    SendMessageW(lv, LVM_GETTILEINFO, 0, (LPARAM)&tb);
    check("tile info columns", 3, (long)tb.cColumns);
    check("tile info column 3", 10, (long)back[2]);

    // the rectangles: the cell, the image at the left centred, the name and two lines right of it
    RECT b = {}, ic = {}, lb = {}, sel = {};
    b.left = LVIR_BOUNDS; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&b);
    ic.left = LVIR_ICON; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&ic);
    lb.left = LVIR_LABEL; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&lb);
    sel.left = LVIR_SELECTBOUNDS; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&sel);
    check("tile width", 218, b.right - b.left);
    check("tile height", 56, b.bottom - b.top);
    check("image left", b.left + 4, ic.left);
    check("image centred", b.top + 4, ic.top);
    check("label after the image", ic.right + 5, lb.left);
    TEXTMETRICW tm = {};
    HDC dc = GetDC(lv);
    SelectObject(dc, (HFONT)SendMessageW(lv, WM_GETFONT, 0, 0));
    GetTextMetricsW(dc, &tm);
    ReleaseDC(lv, dc);
    check("three lines (two non-empty tile lines)", 3 * tm.tmHeight, lb.bottom - lb.top);
    check("selection 2 px inside", b.left + 2, sel.left);
    check("selection height", 52, sel.bottom - sel.top);
    RECT b1 = {};
    b1.left = LVIR_BOUNDS; SendMessageW(lv, LVM_GETITEMRECT, 1, (LPARAM)&b1);
    check("next tile to the right", b.left + 218, b1.left);
    LVHITTESTINFO ht = {};
    ht.pt.x = lb.left + 3; ht.pt.y = lb.top + tm.tmHeight + 2;   // on the first tile line
    check("hit on a tile line", 0, (long)SendMessageW(lv, LVM_HITTEST, 0, (LPARAM)&ht));

    // a style change (or another view) ends the tiles
    SendMessageW(lv, LVM_SETVIEW, LV_VIEW_ICON, 0);
    check("icon view again", LV_VIEW_ICON, (long)SendMessageW(lv, LVM_GETVIEW, 0, 0));
    SendMessageW(lv, LVM_SETVIEW, LV_VIEW_TILE, 0);
    SetWindowLongW(lv, GWL_STYLE, (GetWindowLongW(lv, GWL_STYLE) & ~LVS_TYPEMASK) | LVS_REPORT);
    check("style ends tiles", LV_VIEW_DETAILS, (long)SendMessageW(lv, LVM_GETVIEW, 0, 0));
    SetWindowLongW(lv, GWL_STYLE, (GetWindowLongW(lv, GWL_STYLE) & ~LVS_TYPEMASK) | LVS_ICON);

    // no labels: the label is empty under the image, the selection the image
    SendMessageW(lv, LVM_SETICONSPACING, 0, MAKELPARAM(110, 105));
    SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_HIDELABELS, LVS_EX_HIDELABELS);
    SendMessageW(lv, LVM_ARRANGE, LVA_DEFAULT, 0);
    ic.left = LVIR_ICON; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&ic);
    lb.left = LVIR_LABEL; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&lb);
    check("hidden label height", 0, lb.bottom - lb.top);
    check("hidden label under the image", ic.bottom, lb.top);
    SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_HIDELABELS, 0);
    lb.left = LVIR_LABEL; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&lb);
    check("label back", 1, lb.bottom - lb.top >= tm.tmHeight);

    // XP's tiles (as XP's defview sets them): autosized from the icon and 20 'm's, the
    // image 2 + 2 px in and centred, the text right of its part (image + 3 x 2 px) and
    // the 1 px margin; leaving the view gives the icon spacing back
    tvi = {};
    tvi.cbSize = sizeof tvi;
    tvi.dwMask = LVTVIM_TILESIZE | LVTVIM_COLUMNS | LVTVIM_LABELMARGIN;
    tvi.dwFlags = LVTVIF_AUTOSIZE; tvi.cLines = 2; tvi.rcLabelMargin = { 1, 1, 1, 1 };
    SendMessageW(lv, LVM_SETTILEVIEWINFO, 0, (LPARAM)&tvi);
    SendMessageW(lv, LVM_SETVIEW, LV_VIEW_TILE, 0);
    RECT em = {};
    dc = GetDC(lv);
    SelectObject(dc, (HFONT)SendMessageW(lv, WM_GETFONT, 0, 0));
    DrawTextW(dc, L"m", 1, &em, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    ReleaseDC(lv, dc);
    int xw = 8 + 48 + 1 + 20 * (em.right - em.left) + 1;
    int xh = 8 + (48 > 2 + 3 * (em.bottom - em.top) ? 48 : 2 + 3 * (em.bottom - em.top));
    got = {};
    got.cbSize = sizeof got;
    SendMessageW(lv, LVM_GETTILEVIEWINFO, 0, (LPARAM)&got);
    check("xp tile: label margin kept", LVTVIM_LABELMARGIN, (long)(got.dwMask & LVTVIM_LABELMARGIN));
    check("xp tile: autosize", LVTVIF_AUTOSIZE, (long)got.dwFlags);
    check("xp tile width", xw, got.sizeTile.cx);
    check("xp tile height", xh, got.sizeTile.cy);
    b.left = LVIR_BOUNDS; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&b);
    ic.left = LVIR_ICON; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&ic);
    lb.left = LVIR_LABEL; SendMessageW(lv, LVM_GETITEMRECT, 0, (LPARAM)&lb);
    check("xp image left", b.left + 4, ic.left);
    check("xp image top", b.top + 2 + (xh - 4 - 48) / 2, ic.top);
    check("xp text left", b.left + 2 + 48 + 6 + 1, lb.left);
    check("xp text: name and two lines", 3 * tm.tmHeight, lb.bottom - lb.top);
    check("xp text centred", b.top + 2 + 1 + (xh - 4 - 2 - 3 * tm.tmHeight - 2) / 2, lb.top);
    SendMessageW(lv, LVM_SETVIEW, LV_VIEW_ICON, 0);
    DWORD sp = (DWORD)SendMessageW(lv, LVM_GETITEMSPACING, FALSE, 0);
    check("icon spacing back after xp tiles", 110, LOWORD(sp));

    // Shift+click selects the items between the mark and the clicked one in list
    // order in every view; Ctrl+Shift+click the rectangle between them in the icon
    // views (XP's Shift+click there; the swap is the user's choice, listview.c)
    HWND sl = CreateWindowExW(0, WC_LISTVIEWW, nullptr, WS_CHILD | WS_VISIBLE | LVS_ICON | LVS_AUTOARRANGE, 0, 0, 400, 400, top, nullptr, nullptr, nullptr);
    SendMessageW(sl, LVM_SETIMAGELIST, LVSIL_NORMAL, (LPARAM)il);
    c = {};
    c.mask = LVCF_TEXT | LVCF_WIDTH; c.cx = 100; c.pszText = (LPWSTR)L"Name";
    SendMessageW(sl, LVM_INSERTCOLUMNW, 0, (LPARAM)&c);
    for (int i = 0; i < 12; i++) {
        wchar_t name[8] = { L'i', L't', L'e', L'm', (wchar_t)(L'a' + i), 0 };
        LVITEMW it = {};
        it.mask = LVIF_TEXT; it.iItem = i; it.pszText = name;
        SendMessageW(sl, LVM_INSERTITEMW, 0, (LPARAM)&it);
    }
    SendMessageW(sl, LVM_SETICONSPACING, 0, MAKELPARAM(90, 80));
    SendMessageW(sl, LVM_ARRANGE, LVA_DEFAULT, 0);
    auto click = [&](int item, WPARAM keys) {
        RECT r = {};
        r.left = LVIR_LABEL;
        SendMessageW(sl, LVM_GETITEMRECT, item, (LPARAM)&r);
        LPARAM at = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        SendMessageW(sl, WM_LBUTTONDOWN, MK_LBUTTON | keys, at);
        SendMessageW(sl, WM_LBUTTONUP, keys, at);
    };
    auto selected = [&]() {
        long bits = 0;
        for (int i = 0; i < 12; i++)
            if (SendMessageW(sl, LVM_GETITEMSTATE, i, LVIS_SELECTED)) bits |= 1L << i;
        return bits;
    };
    RECT r0 = {}, r1 = {};
    r0.left = r1.left = LVIR_BOUNDS;
    SendMessageW(sl, LVM_GETITEMRECT, 0, (LPARAM)&r0);
    SendMessageW(sl, LVM_GETITEMRECT, 1, (LPARAM)&r1);
    check("icons: a row of several", 1, r1.top == r0.top);
    int per_row = 0;
    for (int i = 0; i < 12; i++) {
        RECT ri = {};
        ri.left = LVIR_BOUNDS;
        SendMessageW(sl, LVM_GETITEMRECT, i, (LPARAM)&ri);
        if (ri.top == r0.top) per_row++;
    }
    check("icons: four to a row", 4, per_row);
    long range = 0;
    for (int i = 2; i <= 7; i++) range |= 1L << i;
    click(2, 0);
    click(7, MK_SHIFT);
    check("icons: Shift+click 2..7 in list order", range, selected());
    // items 2 and 7 are columns 2 and 3 of rows 0 and 1: the block is 2, 3, 6, 7
    click(2, 0);
    click(7, MK_SHIFT | MK_CONTROL);
    check("icons: Ctrl+Shift+click the block", (1L << 2) | (1L << 3) | (1L << 6) | (1L << 7), selected());
    SendMessageW(sl, LVM_SETVIEW, LV_VIEW_DETAILS, 0);
    click(2, 0);
    click(7, MK_SHIFT);
    check("details: Shift+click 2..7", range, selected());
    click(9, MK_CONTROL);
    click(11, MK_SHIFT | MK_CONTROL);
    check("details: Ctrl+Shift+click adds the range", range | (1L << 9) | (1L << 10) | (1L << 11), selected());

    DestroyWindow(top);
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
