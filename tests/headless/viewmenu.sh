#!/bin/sh
# The Longhorn frame's view choice in one place (flxp.ini view_menu): under slate4051 (luxwm) the command bar's Views
# drop-down chooses the view (Details, then Tiles: the folder's line in flxp-views follows) and no view button sits at the
# bottom of the left pane (the strip there is the pane's plain colour); view_menu = pane brings 4074's button back.
# 1000 x 700 client, the Views drop-down at (481, 65), the pane's foot 12 rows above the bottom, x 4..93. Needs Xvfb,
# xdotool, ImageMagick and the user's (or LHDE_WINDOWS's) slate4051 style; prints "skip: ..." and passes without them.
# Usage: tests/headless/viewmenu.sh [:DISPLAY]
D=${1:-:78}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/flxp
for t in Xvfb xdotool import; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
styles=$("$TOP/build/bin/lhde-theme" find styles 2>/dev/null)
[ -f "$styles/slate4051.msstyles" ] || { echo "skip: no slate4051 style imported"; exit 0; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
F=$T/files
mkdir -p $T/home/.config/lhde "$F"
for i in 1 2 3 4 5; do echo $i > "$F/f$i.txt"; done
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache LHDE_WINDOWS=${styles%/index/styles} DISPLAY=$D
unset LHDE_DATA LHDE_SETTINGS
printf '[theme]\nname = slate4051\n' > $T/home/.config/lhde/settings.ini
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1280x900x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
LHWM_THEME=slate4051 "$TOP/build/bin/luxwm" > $T/luxwm.log 2>&1 & PW=$!
wm_up() { xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; }
wait_for 20 wm_up || echo "note: luxwm did not announce itself"
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
# the number of colours along the pane's foot: 1 when nothing is drawn there
foot_colours() { import -window "$W" -crop 90x1+4+688 +repage -depth 8 txt:- 2>/dev/null | sed -n 's/.*#\([0-9A-Fa-f]\{6\}\).*/\1/p' | sort -u | wc -l | tr -d ' '; }
view_is() { grep -q "^$F	$1" $T/home/.local/state/lhde/flxp-views 2>/dev/null; }
start() {
    "$B" --geometry 1000x700+0+0 "$F" > $T/out 2>&1 & P=$!
    W=$(wait_window 30 --class Flxp)
    [ -n "$W" ] && { xdotool windowfocus --sync $W 2>/dev/null; sleep 1.5; }
}
stop() { kill $P 2>/dev/null; wait $P 2>/dev/null; }
views() { xdotool mousemove --window $W 481 65 sleep .1 mousedown 1 sleep .1 mouseup 1; sleep .7; xdotool key "$1"; }
start
if [ -z "$W" ]; then bad "no Explorer window"; cat $T/out; else
    n=$(foot_colours)
    if [ "$n" = 1 ]; then ok "no view button at the pane's foot"; else bad "the pane's foot has $n colours (a view button?)"; fi
    views d
    if wait_for 5 view_is details; then ok "the toolbar's Views drop-down: Details"; else bad "Views > Details: flxp-views has $(cat $T/home/.local/state/lhde/flxp-views 2>/dev/null)"; fi
    views s
    if wait_for 5 view_is tiles; then ok "the toolbar's Views drop-down: Tiles"; else bad "Views > Tiles: flxp-views has $(cat $T/home/.local/state/lhde/flxp-views 2>/dev/null)"; fi
    stop
    printf '[flxp]\nview_menu = pane\n' > $T/home/.config/lhde/flxp.ini
    start
    n=$(foot_colours)
    if [ "$n" -gt 1 ]; then ok "view_menu = pane: 4074's view button at the pane's foot"; else bad "view_menu = pane: nothing at the pane's foot"; fi
    stop
fi
kill $PW 2>/dev/null; wait $PW 2>/dev/null
stop_xvfb
[ $fails = 0 ] && echo PASS || { echo "FAIL ($fails)"; exit 1; }
