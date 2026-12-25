// The horizontal task band of 4051's Explorer (frame=longhorn, optional:
// taskpane=1 / --taskpane / View > Task Band): the band under the command bar,
// left to right the preview, the details and the tasks, as 4051's preview pane:
// - nothing selected: the folder's image faded at the left and "N items" /
//   "in this folder" over it, the folder's tasks;
// - one item: its thumbnail (a picture, framed in white) or its icon, the
//   name, the values of shell/details (two 180 px columns, an empty editable
//   property as its invitation) and "all properties..."; a click on an
//   editable value or its invitation opens an editor in its place (4051's
//   popup editor per row), which keeps what was typed when it closes (Enter,
//   or the focus going elsewhere; Escape drops it);
// - several: a stack of up to 7 thumbnails, "N items selected", the shared
//   values.
// The picture hangs 10 px below the band (4051's overhang), over the left pane.
// With the theme's Explorer.taskpane = bottom (the 5048/5112 themes: close to
// Vista's details pane) the band lies under the list instead, mirrored: the
// picture hangs 10 px above it and its top edge drags it.
// Expanded (4051's Preview on) and compact (off) differ only in size: the
// preview box is the band's height + 8 wide, the details show only the title
// when compact, the count goes on one line. Tasks take what is right of the
// details (none when less than 200 px are left), 189 px columns, 26 px rows,
// the last slot "more" when they do not all fit. Its background is the command
// bar's: the theme's per-folder Rebar.BACKGROUND strip (lhbar), or with
// taskpane_background = aurora the Longhorn demo's aurora bitmaps by folder kind.
// The XP-extended look (set_xpx) makes it 5048's details pane under the list: the item's icon, name and type, its
// properties as "Label : value" in columns, the tasks right of them; compact 68 rows (5048's), expanded the editable
// fields as the band has them.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "places.h"
#include "shell/details.h"
#include "shell/namespace.h"
#include "w32/w32.h"

namespace taskpane {

struct Callbacks {
    void (*command)(int id, bool on_selection);   // a task link: a verb id (ID_NEW_FOLDER, ID_SEARCH, ID_PROPERTIES, ...)
    void (*more)(bool on_selection, int x, int y); // "more": the folder's or the selection's menu at screen (x, y)
    void (*resized)() = nullptr;                   // the bottom edge was dragged (height() and compact() changed)
    // the editor of a property row closed with a new value: the item's path (shell/details
    // Info::path, the item it was opened for), the property's id
    void (*edit)(const std::string& path, const std::string& property, const std::string& value) = nullptr;
};

bool wanted();                       // taskpane= (flxp.ini, FLXP_TASKPANE, --taskpane): default off
// The XP-extended look's details pane (before create): the band at the bottom in 5048's details-pane idiom (taskpane.cpp
// layout_xpx), in colours made from the shellstyle's (c), small by default (details_pane_compact, details_pane_height)
void set_xpx(bool on, const places::XpColors& c);
bool xpx();
int height();                        // the band's rows (compact: 48; expanded: taskpane_height)
bool bottom();                       // the band goes under the list (Explorer.taskpane = bottom), else under the command bar
int hang();                          // the rows the preview may hang out of the band (over the left pane)
// 4051's Preview: expanded (126 rows below the command bar by default, dragged
// between 126 and 246) or compact (48; 4051's 150 / 270 / 72 less the command
// bar's 24); remembered as taskpane_compact, the expanded height as
// taskpane_height (the band's bottom edge drags it; under 87 it snaps to
// compact, 4051's split point)
bool compact();
void set_compact(bool on);
void set_room(int rows);             // the rows for the band and the list: expanded only while 150 stay for the list
HWND create(HWND frame, const Callbacks& cb);
void destroy();
HWND window();
void set_folder(const std::shared_ptr<shell::Folder>& f);
// What to show (shell/details), and whether thumbnails may be shown here
// (thumbnails, thumbnails_network); without them the icon
void set_details(const shell::details::Info& in, bool pictures);
void theme_changed();
std::string source();                // what the background is (for --info)

}
