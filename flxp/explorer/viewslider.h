// The XP-extended look's Views drop-down (the toolbar's Views button): Vista's views menu with its slider, over the
// Longhorn views and XP's List and Thumbnails. A popup in the menu's colours and font: Extra Large Icons (256 px),
// Large Icons (96), Medium Icons (48) and Small Icons (16) beside a vertical slider whose thumb sizes the Icons view
// live between the stops (4051's slider is logarithmic: the same here between each pair of stops), a line, then List,
// Details, Tiles and Thumbnails; a click on a name shows that view and closes it, as do Enter and Escape (the view
// stays) and a click outside. XP's Views drop-down was a plain menu and Vista's came after 5048: the mix is taste.
#pragma once
#include "w32/w32.h"
#include "browser.h"

namespace viewslider {

// Modal; the view is changed on the browser as the thumb moves (browser::set_view). Returns the menu command of a
// discrete view chosen (ID_VIEW_LIST, ID_VIEW_DETAILS, ID_VIEW_TILES, ID_VIEW_THUMBNAILS) for the host to run, else 0.
int popup(browser::Browser& b, HWND owner, int x, int y);

}
