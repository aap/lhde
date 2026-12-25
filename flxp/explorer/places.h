// The left pane when the Folders tree is off: common places and the GTK
// bookmarks, where XP shows its task pane.
//
// XP look (visual styles and classic, the explorer's XP frame): sections as
// XP's "Other Places" - a header with the title in Tahoma 8 bold and the
// collapse chevron (shellstyle.dll's IDB_HEADERSECTION 112 and IDB_UP..DOWNHOT
// 100-103 of the style's Shell/<color>/ or resources/xp's classic one, when
// imported; drawn lookalikes otherwise; other
// .msstyles: their ExplorerBar parts), a box below with 16 px icons and
// link-coloured names that underline under the pointer, on the task pane's
// gradient; Places and Bookmarks.
//
// The groups look (Options::groups: the Longhorn hosts, explorer and file
// dialog alike): 4051's white pane with the pre-reset concepts' collapsible
// groups - +/- expanders, link-blue names, the Save File concept's 16 px
// icons (places_icons=0: none, as 4051's plain links), the current folder's
// entry in bold, the 4074 Filter box at the top; Common Places, Computer,
// Bookmarks (standard_spec) unless the host gives its own (Options::spec).
//
// The XP-extended look (Options::xp_colours, the explorer's look = xpx) is the groups look in the colours of
// the XP task pane it replaces (a vision look; places.cpp load_look).
//
// The groups: Places (Desktop, Home, Documents and Pictures - XDG user dirs,
// when they exist - My Computer, Trash), Bookmarks (shell/bookmarks, re-read
// when the file changes (polled); folders dropped on the group become
// bookmarks there) and Custom groups of the host's places (the dialog's
// Common Places: Recent Places, Desktop, Home, App Location). A click opens;
// the context menu has Open, Open in New Window (Options::new_window) and,
// for bookmarks, Rename (in place) and Remove. Drops: on the Bookmarks group
// (header, entries, gaps) folders become bookmarks at the insertion mark and
// files are refused; on another group's entry the files go there.
//
// The XP look's last section, Details (the explorer: Options::details), is
// XP's Details rollout: the mini preview of one picture
// (fitted into 150 x 100, left), the name in bold, the type and the
// "Label: value" lines of shell/details.h, each wrapped, 5 px apart (the type
// right under the name), black (classic: the window text); several items:
// "N items selected." and the total size. XP folds it unless the folder is My
// Computer; once folded or opened here it stays so (places_details = 0|1).
#pragma once
#include <string>
#include <vector>
#include "shell/details.h"
#include "w32/w32.h"

namespace places {

struct Callbacks {
    void (*navigate)(const std::string& path);
    std::string (*current_dir)();               // "" when the folder shown is not a directory
    void (*filter)(const std::string& text);    // the Longhorn "Filter by" box, as typed
    void (*filter_done)();                      // Enter in it: back to the list
    void (*group_toggled)(const std::string& title, bool collapsed) = nullptr;   // a header folded (to remember it)
    std::string (*current_path)() = nullptr;    // the folder shown, also a virtual one (the groups look's bold entry)
};

struct Place { std::string label, path, icon; };

struct GroupSpec {
    enum Kind { Places, Bookmarks, Custom, Details } kind = Custom;
    std::string title;
    std::vector<Place> places;                  // Custom
    bool collapsed = false;
};

struct Options {
    bool groups = false;                        // the groups look (the Longhorn hosts); else XP's task pane
    bool new_window = true;                     // "Open in New Window" in the menu (spawns this program)
    std::vector<GroupSpec> spec;                // the groups look's groups; empty: standard_spec()
    std::string remember;                       // a setting keeping the folded groups' titles ("" = none)
    bool details = false;                       // the XP look's Details section (the explorer)
    // the groups look in the colours of the XP task pane it stands for (the explorer's XP-extended look): the pane in
    // the shellstyle's section colour, bold titles in its title colour, the names in its link colours
    bool xp_colours = false;
};

HWND create(HWND parent, int id, const Callbacks& cb, const Options& o);
std::vector<GroupSpec> standard_spec();        // Common Places (Desktop, Home, Documents, Pictures, Trash), Computer, Bookmarks
GroupSpec computer_group();                     // My Computer and the drives
bool icons();                                   // the groups look's icons (places_icons)
void set_icons(bool on);                        // and remembered
void destroy();                         // the host goes (the dialog: the statics are free again)
void folder_changed();                  // the host shows another folder (the bold entry)
// An XDG user directory ($XDG_CONFIG_HOME/user-dirs.dirs, e.g. XDG_DOCUMENTS_DIR,
// else ~/<fallback>) when it exists and is not $HOME, else ""
std::string user_dir(const char* key, const char* fallback);
void set_longhorn(bool longhorn);       // a frame switch between the XP and the groups look
void set_look(bool groups, bool xp_colours);   // the same, the groups look perhaps in the shellstyle's colours
// The colours of XP's task pane under the current visual style (the shellstyle variant's, an ExplorerBar style's, or
// classic's system colours), for the XP-extended look's other panes; h: a window of the program (for OpenThemeData)
struct XpColors {
    COLORREF pane1 = 0, pane2 = 0;      // the pane's vertical gradient
    COLORREF body = 0;                  // a section's box
    COLORREF title = 0, link = 0, link_hot = 0;
    bool classic = false;
};
XpColors xp_colors(HWND h);
HWND window();
void bookmarks_changed();      // re-read now (the pane also notices on its own)
void clear_filter();           // the folder changed: empty the Filter box
// The Details section's content: what the model says, whether the mini
// preview may show (thumbnails allowed there, not the Thumbnails view) and
// XP's default fold for the folder (open on My Computer)
void set_details(const shell::details::Info& in, bool preview, bool open_by_default);
// The groups look: rows kept free at the top (the explorer: what 4051's band
// preview hangs over)
void set_top_inset(int px);

}
