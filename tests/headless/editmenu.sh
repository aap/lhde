#!/bin/sh
# The 4051 task band's editor and a menu (the focus captured by something the user could not dismiss): flxp under slate4051
# with the band, f1.txt read-only with a description. A click on the description opens the band's editor, a word is typed,
# then a right click on f3.txt: the focus leaves the editor, which closes keeping the value, and the list's context menu
# comes up. Saving fails (the file is read-only); its error box used to run inside the list's mouse tracking and the menu
# loop, under their capture and pointer grab: half drawn under the menu, the menu coming back after it. Now the menu is up
# alone, Escape closes it and only then the box comes, Enter closes the box and no menu comes back; a click on f4.txt then
# selects it (Ctrl+C offers it: the window is alive and takes input). Under luxwm and without a window manager.
# Needs Xvfb, xdotool, xclip, getfattr / setfattr and the user's (or LHDE_WINDOWS's) slate4051 style; prints "skip: ..."
# and passes without them. Usage: tests/headless/editmenu.sh [:DISPLAY]
D=${1:-:77}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/flxp
. "$(dirname "$0")/xattrs.sh"
for t in Xvfb xdotool xclip getfattr setfattr; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
styles=$("$TOP/build/bin/lhde-theme" find styles 2>/dev/null)
[ -f "$styles/slate4051.msstyles" ] || { echo "skip: no slate4051 style imported"; exit 0; }
T=$(mktemp -d)
trap 'chmod -R u+w "$T"; rm -rf "$T"' EXIT
F=$T/files
mkdir -p $T/home/.config/lhde "$F"
for i in 1 2 3 4 5 6 7 8; do echo $i > "$F/f$i.txt"; done
if ! setfattr -n user.lux.desc -v hello "$F/f1.txt" 2>/dev/null; then echo "skip: no user xattrs in $T"; exit 0; fi
chmod a-w "$F/f1.txt"
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache LHDE_WINDOWS=${styles%/index/styles} DISPLAY=$D FLXP_LHWM=1
unset LHDE_DATA LHDE_SETTINGS
printf '[theme]\nname = slate4051\n' > $T/home/.config/lhde/settings.ini
printf '[flxp]\ntaskpane = 1\ntaskpane_compact = 0\ndefault_view_longhorn = icons\n' > $T/home/.config/lhde/flxp.ini
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1280x900x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
nwin() { xdotool search --onlyvisible --class Flxp 2>/dev/null | wc -l | tr -d ' '; }
box() { xdotool search --onlyvisible --name '^flxp$' 2>/dev/null | head -1; }
has_box() { [ -n "$(box)" ]; }
no_box() { [ -z "$(box)" ]; }
more() { [ "$(nwin)" -gt "$1" ]; }
back() { [ "$(nwin)" = "$1" ]; }
# client coordinates of 1000 x 700 (FLXP_LHWM: the 4074 header as under luxwm; the icons' first row at y 251, 94 px apart from x 270)
at() { xdotool mousemove --window $W "$1" "$2"; }
click() { at "$1" "$2"; xdotool sleep .1 mousedown "$3" sleep .1 mouseup "$3"; }
offered() { xclip -o -selection clipboard -t x-special/gnome-copied-files 2>/dev/null | grep -q "/f4\.txt$"; }
run() {   # LABEL: one round
    "$B" --geometry 1000x700+0+0 "$F" > $T/out 2>&1 & P=$!
    W=$(wait_window 30 --class Flxp)
    if [ -z "$W" ]; then bad "$1: no Explorer window"; cat $T/out; kill $P 2>/dev/null; wait $P 2>/dev/null; return; fi
    xdotool windowfocus --sync $W 2>/dev/null; sleep 1.5
    n0=$(nwin)
    click 270 251 1; sleep .7                     # f1.txt: the band shows its description
    click 359 118 1; sleep .7                     # the description: the editor
    xdotool type --delay 30 " more"; sleep .3
    click 458 251 3                               # a right click on f3.txt
    if wait_for 5 more $n0; then ok "$1: the context menu is up"; else bad "$1: no context menu"; fi
    sleep .7
    if no_box; then ok "$1: no error box while the menu is up"; else bad "$1: the error box came up inside the menu"; fi
    xdotool key Escape
    if wait_for 5 has_box; then ok "$1: Escape closes the menu, then the error box comes"; else bad "$1: no error box after the menu"; fi
    xdotool windowfocus --sync "$(box)" 2>/dev/null; xdotool key Return
    if wait_for 5 no_box; then ok "$1: Enter closes the box"; else bad "$1: the box stays"; fi
    sleep 1
    if back $n0; then ok "$1: no menu comes back"; else bad "$1: $(nwin) windows up after the box, $n0 before (a menu came back?)"; fi
    click 552 251 1; sleep .7                     # f4.txt
    xdotool key ctrl+c
    if wait_for 5 offered; then ok "$1: a click on f4.txt selects it (Ctrl+C offers it)"; else bad "$1: f4.txt not offered after a click and Ctrl+C"; fi
    [ "$(getfattr --only-values -n user.lux.desc "$F/f1.txt" 2>/dev/null)" = hello ] && ok "$1: f1.txt's description unchanged" ||
        bad "$1: f1.txt's description changed"
    kill $P 2>/dev/null; wait $P 2>/dev/null
}
LHWM_THEME=slate4051 "$TOP/build/bin/luxwm" > $T/luxwm.log 2>&1 & PW=$!
wm_up() { xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; }
wait_for 20 wm_up || echo "note: luxwm did not announce itself"
run luxwm
kill $PW 2>/dev/null; wait $PW 2>/dev/null
run "no window manager"
stop_xvfb
[ $fails = 0 ] && echo PASS || { echo "FAIL ($fails)"; exit 1; }
