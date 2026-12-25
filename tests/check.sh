#!/bin/sh
# make check: the tests that run without Microsoft files, from the top of the
# tree after make. Each prints ok/FAIL/skip; the exit status is the number of
# failures. Tests that need assets skip when these are absent:
#   ut-dump      the visual styles in $LHDE_STYLES (default: lhde-theme find styles, the
#                Windows tree's index/styles)
#   headless/*   Xvfb and xdotool (clipboard.sh also xclip, luxshot.sh, luxattr.sh and properties.sh getfattr and setfattr, editmenu.sh xclip, getfattr, setfattr and slate4051, viewmenu.sh ImageMagick and slate4051, luxpad.sh python3, luxview.sh xprop, xwininfo and ImageMagick, luxfind.sh getfattr and setfattr, detailsrow.sh ImageMagick, filter.sh and runas.sh setfattr
#   headless/*   Xvfb and xdotool (clipboard.sh also xclip, luxshot.sh, luxattr.sh and properties.sh getfattr and setfattr, luxpad.sh python3, luxview.sh xprop, xwininfo and ImageMagick, mupf.sh and mupfmd.sh mupf (MuPDF), python3 and ImageMagick, mupftabs.sh mupf and python3, mupfheader.sh the same and xwininfo, an imported Longhorn style (picom for the glass), detailsrow.sh ImageMagick, filter.sh and runas.sh setfattr
#                and the jade4074 style, alttab.sh xprop, xwininfo and ImageMagick, sidebar.sh xprop, xwininfo, xwd and ImageMagick, startmenu.sh xprop and python3, menushadow.sh
#                xwininfo, xwd, xsetroot, xterm, python3 and ImageMagick, starticon.sh xprop and ImageMagick (luna when imported),
#                thumbsmem.sh ImageMagick, slowpath.sh and slowpath-ui.sh python3 with PIL, thumbdocs.sh ImageMagick and pdftoppm or mutool (gs, ddjvu and c44 for its PS and DjVu), nowm.sh xprop, xwininfo and ImageMagick, fvwm2 when installed, xpx.sh ImageMagick (luna for its colours), xsession.sh xprop and
#                dbus-daemon, picom when installed, fullscreen.sh xprop, xwininfo, xwd and ImageMagick, picom when installed, timerbusy.sh xwd, picom when installed, measure.sh python3, picom when installed (its demo part the imported preview-pane scene),
#                activation.sh xprop, xwininfo, python3 and an imported Longhorn style, picom when installed, luximport.sh python3 and a Windows
#                tree with xp and 4074, as import-inspect.sh); displays :71-:73,
#                LHDE_TEST_DISPLAYS="A B C" for others
cd "$(dirname "$0")/.." || exit 1
fails=0
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
result() {   # NAME STATUS LOG
    if [ "$2" = 0 ]; then echo "ok    $1"; else echo "FAIL  $1 (exit $2; its FAIL lines, then the log's tail)"; grep -a '^ *FAIL' "$3" | sed 's/^/      /' | head -n 20; sed 's/^/      /' "$3" | tail -n 20; fails=$((fails + 1)); fi
}
skip() { echo "skip  $1: $2"; }
have() { command -v "$1" >/dev/null 2>&1; }

# the shim's kernel/CRT/registry/resources/usp10 tests
build/tests/w32/kerneltest build/tests/w32 "$T" > "$T/kerneltest.log" 2>&1
result "kerneltest ($(tail -n 1 "$T/kerneltest.log"))" $? "$T/kerneltest.log"
# GDI semantics drawn into a DIB section
build/tests/w32/gditest "$T/gditest.ppm" > "$T/gditest.log" 2>&1
result gditest $? "$T/gditest.log"
# font linking (share/fonts/fontlink.ini, then fontconfig): a character the face lacks drawn and measured with a face that
# has it, Latin pixel for pixel as without linking
build/tests/w32/fontlink > "$T/fontlink.log" 2>&1
result "fontlink ($(tail -n 1 "$T/fontlink.log"))" $? "$T/fontlink.log"
# the copy/move engine (in fresh directories under $TMPDIR and /dev/shm)
build/tests/fileops_test > "$T/fileops.log" 2>&1
result "fileops_test ($(tail -n 1 "$T/fileops.log"))" $? "$T/fileops.log"
# the copy/move dialogs' texts against XP's (sizes, dates, CopyError's messages)
build/tests/w32/fileopuitest > "$T/fileopui.log" 2>&1
result "fileopuitest ($(tail -n 1 "$T/fileopui.log"))" $? "$T/fileopui.log"
# flxp's lookups in lhde's data directories (shell/lhdata.h) on a fake import
build/tests/lhdatatest > "$T/lhdata.log" 2>&1
result "lhdatatest ($(tail -n 1 "$T/lhdata.log"))" $? "$T/lhdata.log"
# the icon keys' images (shell::key_icon: a program's window icon from a key) with nothing imported
build/tests/keyicontest > "$T/keyicon.log" 2>&1
result "keyicontest ($(tail -n 1 "$T/keyicon.log"))" $? "$T/keyicon.log"
# Shell.start_icon's picture (shell/starticon.h): windows by default, the drawings at each size, auto by uname, a file, a key
build/tests/starticontest > "$T/starticon-model.log" 2>&1
result "starticontest ($(tail -n 1 "$T/starticon-model.log"))" $? "$T/starticon-model.log"
# the Explorer's view model (shell/viewmodel.h): views, sizes, 4074's slider stops, memory
build/tests/viewmodeltest > "$T/viewmodel.log" 2>&1
result "viewmodeltest ($(tail -n 1 "$T/viewmodel.log"))" $? "$T/viewmodel.log"
# a colour swatch as an icon (the Details view's Color column) through an image list
if [ -n "$DISPLAY" ]; then   # an image list needs the shim's screen
    build/tests/w32/swatchtest > "$T/swatch.log" 2>&1
    result "swatchtest ($(tail -n 1 "$T/swatch.log"))" $? "$T/swatch.log"
else skip swatchtest "no DISPLAY"; fi
# the details model (shell/details.h): XP's Details lines, 4051's band values
build/tests/detailstest > "$T/details.log" 2>&1
result "detailstest ($(tail -n 1 "$T/details.log"))" $? "$T/details.log"
# the shell layer and the catalogue (liblhcat): details::write into the journal, read_stored from a catalogued folder
build/tests/cattest > "$T/cat.log" 2>&1
result "cattest ($(tail -n 1 "$T/cat.log"))" $? "$T/cat.log"
# a slow folder's listing (shell/lister.h): readdir's names and the lister's stats add up to the full listing
build/tests/listertest > "$T/lister.log" 2>&1
result "listertest ($(tail -n 1 "$T/lister.log"))" $? "$T/lister.log"
# the Details columns' layout (shell/columns.h) and the per-folder records of flxp-views, on a scratch state directory
build/tests/columnstest > "$T/columns.log" 2>&1
result "columnstest ($(tail -n 1 "$T/columns.log"))" $? "$T/columns.log"
# the thumbnails' memory bounds (shell/thumbs.h, gdi/image.h): big pictures into small thumbnails without their full image
build/tests/thumbstest > "$T/thumbs.log" 2>&1
result "thumbstest ($(tail -n 1 "$T/thumbs.log"))" $? "$T/thumbs.log"
# luxview's view model (apps/luxview/model.h): the list's order, generations, the prefetch, the budget, closing during a decode
build/tests/luxviewtest > "$T/luxview-model.log" 2>&1
result "luxviewtest ($(tail -n 1 "$T/luxview-model.log"))" $? "$T/luxview-model.log"
# mupf's page layout and render cache (apps/mupf/layout.h): the layouts, the fits, the current page, the cache's budget
build/tests/mupftest > "$T/mupf-layout.log" 2>&1
result "mupftest ($(tail -n 1 "$T/mupf-layout.log"))" $? "$T/mupf-layout.log"
# mupf's Markdown (apps/mupf/markdown.h): md4c's HTML for GitHub's dialect, the headings' anchors, the task boxes, front matter
build/tests/mdtest > "$T/mupf-md.log" 2>&1
result "mdtest ($(tail -n 1 "$T/mupf-md.log"))" $? "$T/mupf-md.log"
# lhde-import's overwrite policy (kept without --force, written with it) on a scratch tree and a stand-in file
tests/import-policy.sh > "$T/import.log" 2>&1
result "import-policy ($(tail -n 1 "$T/import.log"))" $? "$T/import.log"
# lhde-import --inspect / --only / --progress / --remove / --fetch-free and lhde-pack --everything over the Windows tree (read
# only; the pack in $T, made once for this and headless/luximport.sh)
TW=${LHDE_WINDOWS:-${XDG_DATA_HOME:-$HOME/.local/share}/lhde-windows}
if [ -f "$TW/xp/source.ini" ] && [ -f "$TW/4074/source.ini" ] && tools/lhde-pack --everything "$TW" --out "$T" --name tree --no-annotate > "$T/tree-pack.log" 2>&1; then
    export LHDE_TEST_PACK="$T/tree.zip"
fi
tests/import-inspect.sh > "$T/import-inspect.log" 2>&1; rc=$?
result "import-inspect ($(tail -n 1 "$T/import-inspect.log"))" $rc "$T/import-inspect.log"
# Display Properties' Desktop lists (flxp-settings --list desktop, no window) on a scratch home and Windows tree
tests/settings-lists.sh > "$T/settings-lists.log" 2>&1
result "settings-lists ($(tail -n 1 "$T/settings-lists.log"))" $? "$T/settings-lists.log"
# lhde-import's Aero patches (by sha256, the unknown one by its bytes) and which dropped-in styles get a frame set, stand-in files
python3 -I tests/aero-patches.py > "$T/aero-patches.log" 2>&1
result "aero-patches ($(tail -n 1 "$T/aero-patches.log"))" $? "$T/aero-patches.log"
# docs/KEYS.md against luxwm's default key table: every default listed, the Super keys it calls free unbound
python3 -I tests/keys-doc.py > "$T/keys-doc.log" 2>&1
result "keys-doc ($(tail -n 1 "$T/keys-doc.log"))" $? "$T/keys-doc.log"
# share/icons/flags is what tools/start_icons.py draws, byte for byte (the drawings are made, not edited)
mkdir -p "$T/flags" && python3 -I tools/start_icons.py "$T/flags" > /dev/null 2> "$T/flags.log" && diff -r "$T/flags" share/icons/flags >> "$T/flags.log" 2>&1
result "start_icons.py (share/icons/flags redrawn identically)" $? "$T/flags.log"
# Folder Options' File Types model: the extensions, where a default comes from, Change / Restore, the actions' copy, New / Delete
build/tests/filetypestest > "$T/filetypes.log" 2>&1
result "filetypestest ($(tail -n 1 "$T/filetypes.log"))" $? "$T/filetypes.log"
# which program opens a type: lhde-mime's verdicts, flxp's reader (assoctest), xdg-mime and gio on a scratch XDG tree; check
python3 -I tests/mime.py > "$T/mime.log" 2>&1
result "mime ($(tail -n 1 "$T/mime.log"))" $? "$T/mime.log"
# libwuxtheme through its own API: every style the user imported
styles=${LHDE_STYLES:-$(build/bin/lhde-theme find styles 2>/dev/null)}   # liblhde's lookup: the Windows tree's index/styles (docs/LAYOUT.md)
n=0
for f in "$styles"/*.msstyles "$styles"/*/*.msstyles; do
    [ -f "$f" ] || continue
    n=$((n + 1))
    build/bin/ut-dump "$f" --list > "$T/ut-dump.log" 2>&1; st=$?
    # the true size of every frame part without a rect, as luxwm asks for it (a part absent or without a size exits 1; a crash,
    # as on IMAGESELECTTYPE = SIZE without a rect, exits 139)
    for p in CAPTION MAXCAPTION SMALLCAPTION FRAMELEFT FRAMERIGHT FRAMEBOTTOM CLOSEBUTTON MAXBUTTON MINBUTTON RESTOREBUTTON HELPBUTTON \
             SMALLCLOSEBUTTON; do
        [ $st = 0 ] || break
        build/bin/ut-dump "$f" --size-of WINDOW $p 1 true >> "$T/ut-dump.log" 2>&1; r=$?
        [ $r -le 1 ] || { echo "ut-dump --size-of WINDOW $p 1 true: exit $r" >> "$T/ut-dump.log"; st=$r; }
    done
    result "ut-dump $(basename "$f")" $st "$T/ut-dump.log"
done
[ $n = 0 ] && skip ut-dump "no visual styles in ${styles:-the Windows tree (nothing imported: tools/lhde-import)}"

# the programs under Xvfb
set -- ${LHDE_TEST_DISPLAYS:-:71 :72 :73}
if ! have Xvfb || ! have xdotool; then
    skip headless "needs Xvfb and xdotool"
else
    if have xclip; then
        tests/headless/clipboard.sh "$1" > "$T/clipboard.log" 2>&1; result headless/clipboard.sh $? "$T/clipboard.log"
    else
        skip headless/clipboard.sh "needs xclip"
    fi
    tests/headless/dnd.sh "$2" > "$T/dnd.log" 2>&1; result headless/dnd.sh $? "$T/dnd.log"
    tests/headless/lvtiles.sh "$2" > "$T/lvtiles.log" 2>&1; result "headless/lvtiles.sh ($(tail -n 1 "$T/lvtiles.log"))" $? "$T/lvtiles.log"
    tests/headless/modkeys.sh "$1" > "$T/modkeys.log" 2>&1; result headless/modkeys.sh $? "$T/modkeys.log"
    tests/headless/menukeys.sh "$2" > "$T/menukeys.log" 2>&1; result headless/menukeys.sh $? "$T/menukeys.log"
    tests/headless/capbuttons.sh "$3" > "$T/capbuttons.log" 2>&1; rc=$?
    result "headless/capbuttons.sh$(grep -m1 '^skip' "$T/capbuttons.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/capbuttons.log"
    # leaving fullscreen: luxwm's frame back in the first screenshot, not faded in (picom when installed)
    tests/headless/fullscreen.sh "$1" > "$T/fullscreen.log" 2>&1; rc=$?
    result "headless/fullscreen.sh$(grep -m1 '^skip' "$T/fullscreen.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/fullscreen.log"
    tests/headless/timerbusy.sh "$2" > "$T/timerbusy.log" 2>&1; rc=$?
    result "headless/timerbusy.sh$(grep -m1 '^skip' "$T/timerbusy.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/timerbusy.log"
    # tools/lhde-measure's table on a small session, aurorademo's options and --stats
    tests/headless/measure.sh "$3" > "$T/measure.log" 2>&1; rc=$?
    result "headless/measure.sh$(grep -m1 '^skip' "$T/measure.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/measure.log"
    # a focus change: luxwm's frame and flxp's header each painted once, in step (docs/CLIENT-PROTOCOL.md "Activation in step")
    tests/headless/activation.sh "$2" > "$T/activation.log" 2>&1; rc=$?
    result "headless/activation.sh$(grep -m1 '^skip' "$T/activation.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/activation.log"
    tests/headless/filemanager1.sh "$1" > "$T/filemanager1.log" 2>&1; rc=$?
    result "headless/filemanager1.sh$(grep -m1 '^skip' "$T/filemanager1.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/filemanager1.log"
    tests/headless/typing.sh "$3" > "$T/typing.log" 2>&1; result headless/typing.sh $? "$T/typing.log"
    tests/headless/msgbox.sh "$3" > "$T/msgbox.log" 2>&1; result headless/msgbox.sh $? "$T/msgbox.log"
    tests/headless/filedlg.sh "$3" > "$T/filedlg.log" 2>&1; result headless/filedlg.sh $? "$T/filedlg.log"
    # XP's places bar: the portal's places and bookmarks, a click opens one, Remove Bookmark, View > Explorer Bar > Places
    # remembered, none in the Longhorn frame, the Open dialog's the same
    tests/headless/placesbar.sh "$1" > "$T/placesbar.log" 2>&1; result headless/placesbar.sh $? "$T/placesbar.log"
    # a file added after its folder was left is bold on the next visit (the name's ink in Details), plain on the one after
    tests/headless/newfiles.sh "$2" > "$T/newfiles.log" 2>&1; rc=$?
    result "headless/newfiles.sh$(grep -m1 '^skip' "$T/newfiles.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/newfiles.log"
    tests/headless/filter.sh "$2" > "$T/filter.log" 2>&1; rc=$?
    result "headless/filter.sh$(grep -m1 '^skip' "$T/filter.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/filter.log"
    tests/headless/detailsrow.sh "$3" > "$T/detailsrow.log" 2>&1; rc=$?
    result "headless/detailsrow.sh$(grep -m1 '^skip' "$T/detailsrow.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/detailsrow.log"
    tests/headless/alttab.sh "$2" > "$T/alttab.log" 2>&1; rc=$?
    result "headless/alttab.sh$(grep -m1 '^skip' "$T/alttab.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/alttab.log"
    # a click outside an open menu ends it and acts where it was made (docs/CLIENT-PROTOCOL.md "Menus and clicks"), under luxwm
    tests/headless/menus.sh "$3" > "$T/menus.log" 2>&1; result headless/menus.sh $? "$T/menus.log"
    # the 4051 task band's editor closed by a right click: the menu first, then the save's error box, the window taking clicks
    tests/headless/editmenu.sh "$2" > "$T/editmenu.log" 2>&1; rc=$?
    result "headless/editmenu.sh$(grep -m1 '^skip' "$T/editmenu.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/editmenu.log"
    # the Longhorn frame's view choice in the command bar's Views drop-down, no view button at the pane's foot (view_menu)
    tests/headless/viewmenu.sh "$1" > "$T/viewmenu.log" 2>&1; rc=$?
    result "headless/viewmenu.sh$(grep -m1 '^skip' "$T/viewmenu.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/viewmenu.log"
    # every IDC_ cursor as the X cursor theme's double arrows and kin (XFixes reads back the one shown)
    tests/headless/cursors.sh "$2" > "$T/cursors.log" 2>&1; result headless/cursors.sh $? "$T/cursors.log"
    # the size grip in luxpad's status bar and its scroll bars' corner: 4074's dots under jade4074, the double arrow, a drag sizes
    tests/headless/grip.sh "$3" > "$T/grip.log" 2>&1; rc=$?
    result "headless/grip.sh$(grep -m1 '^skip' "$T/grip.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/grip.log"
    # Folder Options' File Types page: typing jumps, Change... writes mimeapps.list, Restore, Edit File Type's New..., New / Delete
    tests/headless/filetypes.sh "$2" > "$T/filetypes-page.log" 2>&1; rc=$?
    result "headless/filetypes.sh$(grep -m1 '^skip' "$T/filetypes-page.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/filetypes-page.log"
    # Default Programs: a role's program picked and applied (settings.ini, the role file), File Types' "Set by" the role
    tests/headless/defprogs.sh "$3" > "$T/defprogs.log" 2>&1; rc=$?
    result "headless/defprogs.sh$(grep -m1 '^skip' "$T/defprogs.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/defprogs.log"
    # flxp's chrome without luxwm, with luxwm, after it, under fvwm2 (the Small header, the full one; the vision header without
    # its deco rows; flxp.ini's look over the theme's)
    tests/headless/nowm.sh "$1" > "$T/nowm.log" 2>&1; rc=$?
    result "headless/nowm.sh$(grep -m1 '^skip' "$T/nowm.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/nowm.log"
    # the XP-extended look under luna: the places pane, the details pane (the selection's name and size), no status bar, Win+X,
    # the Views drop-down's slider menu to Icons at 96 px; the XP look without the key as before
    tests/headless/xpx.sh "$2" > "$T/xpx.log" 2>&1; rc=$?
    result "headless/xpx.sh$(grep -m1 '^skip' "$T/xpx.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/xpx.log"
    # Super+R: the start menu's Run dialog through luxwm, luxshell and flxp-startmenu; [commands] run instead when set
    tests/headless/runkey.sh "$1" > "$T/runkey.log" 2>&1; rc=$?
    result "headless/runkey.sh$(grep -m1 '^skip' "$T/runkey.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/runkey.log"
    # one start-menu provider under luxshell, also when its command name is flxp-taskbar (FreeBSD's for the flxp-startmenu symlink)
    tests/headless/startmenu.sh "$2" > "$T/startmenu.log" 2>&1; rc=$?
    result "headless/startmenu.sh$(grep -m1 '^skip' "$T/startmenu.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/startmenu.log"
    # Super+H hides and shows the sidebar at once, Super+S flips its stacking (neither bar blank), the state survives a restart; [sidebar] animate = 1
    tests/headless/sidebar.sh "$2" > "$T/sidebar.log" 2>&1; rc=$?
    result "headless/sidebar.sh$(grep -m1 '^skip' "$T/sidebar.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/sidebar.log"
    # luxshell's menu shadow is luxwm's (XP's 5 px, ut_menu_shadow_alpha), none with [effects] menu_shadows = 0
    tests/headless/menushadow.sh "$3" > "$T/menushadow.log" 2>&1; rc=$?
    result "headless/menushadow.sh$(grep -m1 '^skip' "$T/menushadow.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/menushadow.log"
    # a Win32 program's menu bar under jade4074 (4074's themed bar), luna (XP's flat bar) and classic, read back at 4074's and XP's pixel values
    tests/headless/menubar.sh "$1" > "$T/menubar.log" 2>&1; rc=$?
    result "headless/menubar.sh$(grep -m1 '^skip' "$T/menubar.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/menubar.log"
    # flxp switched luna -> jade4074 -> classic and back looks as a fresh start under the last theme (icons, colours, bands)
    tests/headless/themeswitch.sh "$2" > "$T/themeswitch.log" 2>&1; rc=$?
    result "headless/themeswitch.sh$(grep -m1 '^skip' "$T/themeswitch.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/themeswitch.log"
    # flxp-taskbar under luxwm: XEmbed icons in 18 px cells, their tooltip, the chevron, Quick Launch, the taskbar menu's Show the Desktop
    tests/headless/taskbar.sh "$3" > "$T/taskbar.log" 2>&1; rc=$?
    result "headless/taskbar.sh$(grep -m1 '^skip' "$T/taskbar.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/taskbar.log"
    # the Start button's picture (Shell.start_icon): windows is the flag as without the key, linux only inside the flag's cell, live
    tests/headless/starticon.sh "$1" > "$T/starticon.log" 2>&1; rc=$?
    result "headless/starticon.sh$(grep -m1 '^skip' "$T/starticon.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/starticon.log"
    # the task band's picture of a folder with two JPEGs is the Icons view's square (folderpictest)
    tests/headless/folderpic.sh "$2" > "$T/folderpic.log" 2>&1; result headless/folderpic.sh $? "$T/folderpic.log"
    # flxp's peak RSS on 600 6000 x 4000 JPEGs at 256 px, the view's images within their budget (needs ImageMagick)
    tests/headless/thumbsmem.sh "$1" > "$T/thumbsmem.log" 2>&1; rc=$?
    result "headless/thumbsmem.sh ($(tail -n 1 "$T/thumbsmem.log"))" $rc "$T/thumbsmem.log"
    # a network folder of 2000 JPEGs under the slowfs.so shim at 50 ms a round trip: the list from readdir at once, the stats
    # after it, EXIF thumbnails before any full decode, the byte budget; the same folder local as before (needs python3's PIL)
    tests/headless/slowpath.sh "$3" > "$T/slowpath.log" 2>&1; rc=$?
    result "headless/slowpath.sh$(grep -m1 '^skip' "$T/slowpath.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/slowpath.log"
    # the same shim with a photo share (150 folders of 30 JPEGs, one of 2000): after the first paint the window's thread
    # asks the slow tree nothing while the list is scrolled, hovered and selected, in the Longhorn and the XP frame
    tests/headless/slowpath-ui.sh "$1" > "$T/slowpath-ui.log" 2>&1; rc=$?
    result "headless/slowpath-ui.sh$(grep -m1 '^skip' "$T/slowpath-ui.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/slowpath-ui.log"
    # a bookmark, a remembered folder and the current directory on a mount whose server hangs: flxp's window and the Open
    # dialog list within 2 s, a hung bookmark opens without holding the window, the main thread asks the hung mount nothing
    tests/headless/slowportal.sh "$2" > "$T/slowportal.log" 2>&1; rc=$?
    result "headless/slowportal.sh$(grep -m1 '^skip' "$T/slowportal.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/slowportal.log"
    # a PDF, a PostScript and a DjVu file's thumbnails made by the thumbnailer entries (lhde's share/thumbnailers), in the cache, on screen
    tests/headless/thumbdocs.sh "$2" > "$T/thumbdocs.log" 2>&1; rc=$?
    result "headless/thumbdocs.sh ($(tail -n 1 "$T/thumbdocs.log"))" $rc "$T/thumbdocs.log"
    tests/headless/luxshot.sh "$1" > "$T/luxshot.log" 2>&1; rc=$?
    result "headless/luxshot.sh$(grep -m1 '^skip' "$T/luxshot.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luxshot.log"
    tests/headless/luxattr.sh "$2" > "$T/luxattr.log" 2>&1; rc=$?
    result "headless/luxattr.sh$(grep -m1 '^skip' "$T/luxattr.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luxattr.log"
    tests/headless/luxpad.sh "$3" > "$T/luxpad.log" 2>&1; rc=$?
    result "headless/luxpad.sh$(grep -m1 '^skip' "$T/luxpad.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luxpad.log"
    # luxview: a folder with a 6000 x 4000 JPEG, the window at once, the walk, zoom, Delete, the slide show, Properties, RSS, the looks
    tests/headless/luxview.sh "$1" > "$T/luxview.log" 2>&1; rc=$?
    result "headless/luxview.sh$(grep -m1 '^skip' "$T/luxview.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luxview.log"
    # luxfind: the results as typed, a tag, an edit while the root cannot be reached, deferred, then committed from the window
    tests/headless/luxfind.sh "$2" > "$T/luxfind.log" 2>&1; rc=$?
    result "headless/luxfind.sh$(grep -m1 '^skip' "$T/luxfind.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luxfind.log"
    # mupf: a PDF written by mkpdf.py, ink on page 1, Page Down, the link, the search's hits, the Contents pane (skips without MuPDF)
    tests/headless/mupf.sh "$2" > "$T/mupf.log" 2>&1; rc=$?
    result "headless/mupf.sh$(grep -m1 '^skip' "$T/mupf.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/mupf.log"
    # mupf on a README.md: the title, ink where the heading, the table and the picture are, the Contents pane, a link to
    # another .md file and back, the file written and laid out again
    tests/headless/mupfmd.sh "$1" > "$T/mupfmd.log" 2>&1; rc=$?
    result "headless/mupfmd.sh$(grep -m1 '^skip' "$T/mupfmd.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/mupfmd.log"
    # mupf's Longhorn header is the Explorer's: the bands of both windows identical but for the crumbs; the crumbs at work
    tests/headless/mupfheader.sh "$3" > "$T/mupfheader.log" 2>&1; rc=$?
    result "headless/mupfheader.sh$(grep -m1 '^skip' "$T/mupfheader.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/mupfheader.log"
    # mupf's tabs: two files a tab each, switching, the pane and the title following, closing
    tests/headless/mupftabs.sh "$1" > "$T/mupftabs.log" 2>&1; rc=$?
    result "headless/mupftabs.sh$(grep -m1 '^skip' "$T/mupftabs.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/mupftabs.log"
    tests/headless/properties.sh "$3" > "$T/properties.log" 2>&1; rc=$?
    result "headless/properties.sh$(grep -m1 '^skip' "$T/properties.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/properties.log"
    # the window and program icons (lhde_app_icon): Open With, Properties' Opens with, luxshell's task buttons, Alt+Tab
    tests/headless/appicons.sh "$1" > "$T/appicons.log" 2>&1; rc=$?
    result "headless/appicons.sh$(grep -m1 '^skip' "$T/appicons.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/appicons.log"
    # luximport, the Install Windows Files wizard: the everything pack inspected, xp alone chosen and installed, luna then resolving
    tests/headless/luximport.sh "$3" > "$T/luximport.log" 2>&1; rc=$?
    result "headless/luximport.sh$(grep -m1 '^skip' "$T/luximport.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/luximport.log"
    # a double click on a file with user.lux.run runs that command
    tests/headless/runas.sh "$1" > "$T/runas.log" 2>&1; rc=$?
    result "headless/runas.sh$(grep -m1 '^skip' "$T/runas.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/runas.log"
    # lhde-session xsession as a display manager runs it: up, ended by luxshell's Log Off and by lhde-session stop, nothing left
    tests/headless/xsession.sh "$2" > "$T/xsession.log" 2>&1; rc=$?
    result "headless/xsession.sh$(grep -m1 '^skip' "$T/xsession.log" | sed 's/^/ (/; s/$/)/')" $rc "$T/xsession.log"
fi

[ $fails = 0 ] && echo "check: all passed" || echo "check: $fails failed"
exit $fails
