// XP's places bar: the column of large icons at the left of the Open and Save dialogs (comdlg32's ctl1, a wrapping
// toolbar themed "Placesbar"), shared by the XP look's file dialog and the Explorer's XP frame, where it is an Explorer
// bar as Folders is (View > Explorer Bar > Places).
//
// The places as XP had them (My Recent Documents, Desktop, My Documents, My Computer; flxp's are the host's: Home in My
// Documents' place, no My Network Places, flxp has no such folder), then the user's bookmarks (shell/bookmarks: the same
// file as the Longhorn places pane's Bookmarks group, re-read when it changes), each one more entry of the same kind.
//
// Measured on XP's template (NEWFILEOPENV2ORD, MS Shell Dlg 8): the bar is 58 x 208 dialog units, 87 x 338 px in Tahoma
// 8; the five places share its height, 67 px an entry (XP: MAXPLACESBARITEMS), 66 in the classic look, whose client edge
// takes 2 px a side; the entry is the bar's width, the 32 px icon and up to two lines of the dialog font below it,
// centred as a block. Themed: the style's Placesbar::Toolbar parts (part 0 the bar, TP_BUTTON's hot, pressed, checked
// and hot-checked for the entries and their text colour; Luna's is its light bar with the white checked box); classic:
// XP's COLOR_BTNSHADOW bar, white text, raised and sunken edges. The entry of the folder shown is checked.
//
// More entries than fit scroll (the wheel, the keys, a scroll bar while there are): XP's bar never held more than five,
// so the scroll bar is ours. Keys as a toolbar's: Up and Down move the focus, Home and End, Enter or Space open, Delete
// removes a bookmark, Shift+F10 or the menu key the menu. The menu: Open, Open in New Window (the Explorer), Remove
// Bookmark. A tooltip names an entry's folder.
//
// A bookmark is shown by its name, never looked at on the window's thread: whether its folder is there is asked on a
// thread of its own, and one that is not is drawn greyed (a folder on a server that does not answer stays as it is until
// the server does).
#pragma once
#include <string>
#include <vector>
#include "w32/w32.h"
#include "commctrl.h"

namespace placesbar {

struct Place { std::string name, path, icon; };

struct Host {
    void* ctx = nullptr;
    void (*navigate)(void* ctx, const std::string& path) = nullptr;
    std::string (*current)(void* ctx) = nullptr;               // the folder shown: its entry is checked
    HIMAGELIST (*images)(void* ctx) = nullptr;                   // the 32 px icons
    int (*icon)(void* ctx, const std::string& key) = nullptr;    // an icon key's image in them
    bool new_window = false;                                     // "Open in New Window" in the menu (spawns flxp)
};

// XP's places: My Recent Documents (::recent), Desktop, Home, My Computer
std::vector<Place> standard_places();
// The bar as a child of parent (rect in its client coordinates): places, then the bookmarks. font: the dialog's (MS
// Shell Dlg 8); entry_h 0: a fifth of XP's template height in that font.
HWND create(HWND parent, int id, const RECT& rect, const Host& host, const std::vector<Place>& places, HFONT font, int entry_h = 0);
// XP's bar's size in a font (58 x 208 dialog units; with the client edge in the classic look)
SIZE template_size(HWND any, HFONT font);
// The width the bar wants at a height: XP's, and a scroll bar's more when its entries do not all fit (the Explorer bar,
// which is not held to a template)
int width(HWND bar, int height);
void folder_changed(HWND bar);                                   // the folder shown changed: the checked entry
void bookmarks_changed(HWND bar);                                // re-read the bookmarks now
std::vector<Place> entries(HWND bar);                            // what it shows (the tests, the dialog's tooltips)

} // namespace placesbar
