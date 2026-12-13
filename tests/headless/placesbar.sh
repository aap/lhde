#!/bin/sh
# XP's places bar in the XP frame's portal (docs/USAGE.md "The places bar"): flxp started on no folder shows it with the
# places (My Recent Documents, Desktop, Home, My Computer) and the bookmarks after them; a click on a bookmark and on My
# Computer opens them; the menu's Remove Bookmark takes one out of the bookmarks file; started on a folder the bar is off
# until View > Explorer Bar > Places, which is remembered (places_bar); the Longhorn frame has none; the Open dialog's bar
# is the same one, its bookmarks past the five places with it. FLXP_TRACE_PLACESBAR says what the bar holds and where it
# is. A HOME and XDG directories of its own. Needs Xvfb and xdotool.
# Usage: tests/headless/placesbar.sh [:DISPLAY]
D=${1:-:75}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/flxp
for t in Xvfb xdotool; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
T=$(mktemp -d)
if [ -n "$PLACESBAR_KEEP" ]; then trap 'echo "kept $T"' EXIT; else trap 'rm -rf "$T"' EXIT; fi
mkdir -p $T/home/.config/lhde $T/home/.config/gtk-3.0 $T/local/sub $T/marks/marked $T/marks/second
printf 'file://%s\nfile://%s Second\n' "$T/marks/marked" "$T/marks/second" > $T/home/.config/gtk-3.0/bookmarks
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D FLXP_TRACE_PLACESBAR=1 TMPDIR=$T
unset LHDE_DATA LHDE_SETTINGS FLXP_LHWM FLXP_FOLDERS
printf '[flxp]\nthumbnails = 0\n' > $T/home/.config/lhde/flxp.ini
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1280x1024x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
fails=0
ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); }
title_is() { [ "$(xdotool getwindowname $W 2>/dev/null)" = "$1" ]; }
has() { grep -q "$1" $T/out; }
nwin() { xdotool search --onlyvisible --class Flxp 2>/dev/null | wc -l; }

start() {   # DIR ARGS...
    _d=$1; shift
    rm -f $T/out
    (cd "$_d" && exec "$B" --geometry 900x600+0+0 "$@") > $T/out 2>&1 & P=$!
    W=$(wait_window 10 --class Flxp)
    [ -n "$W" ] || { bad "no window within 10 s"; return 1; }
    xdotool windowfocus $W 2>/dev/null
}
stop() { kill $P 2>/dev/null; wait $P 2>/dev/null; }
# the middle of entry N (from 0) of the bar, as its last "placesbar: at X,Y WxH entries H" line says
at() {
    _l=$(grep '^placesbar: at ' $T/out | tail -n 1)
    _x=$(echo "$_l" | sed 's/^placesbar: at \([0-9]*\),.*/\1/'); _y=$(echo "$_l" | sed 's/^placesbar: at [0-9]*,\([0-9]*\) .*/\1/')
    _w=$(echo "$_l" | sed 's/.* \([0-9]*\)x[0-9]* entries.*/\1/'); _h=$(echo "$_l" | sed 's/.*entries \([0-9]*\)$/\1/')
    echo "$((_x + _w / 2)) $((_y + $1 * _h + _h / 2))"
}
click_entry() { set -- $(at $1); xdotool mousemove --window $W $1 $2; sleep .3; xdotool click 1; }

# the portal: no folder, the XP frame
if start $T/local; then
    if wait_for 3 has '^placesbar: at '; then ok "portal: the places bar shows ($(grep '^placesbar: at ' $T/out | tail -n 1 | cut -c 12-))"
    else bad "portal: no places bar ($(tail -n 3 $T/out | tr '\n' '|'))"; fi
    if has "^placesbar: My Recent Documents|Desktop|Home|My Computer|marked|Second$"; then ok "portal: the places and the bookmarks"
    else bad "portal: the bar holds $(grep '^placesbar: [^ao]' $T/out | tail -n 1)"; fi
    click_entry 4
    if wait_for 3 title_is marked; then ok "portal: a click on the bookmark opens it"
    else bad "portal: after a click on the bookmark the title is \"$(xdotool getwindowname $W)\""; fi
    click_entry 3
    if wait_for 3 title_is "My Computer"; then ok "portal: a click on My Computer opens it"
    else bad "portal: after a click on My Computer the title is \"$(xdotool getwindowname $W)\""; fi
    # the menu on the second bookmark: Remove Bookmark
    set -- $(at 5); xdotool mousemove --window $W $1 $2; sleep .3; w0=$(nwin); xdotool click 3
    more() { [ "$(nwin)" -gt "$w0" ]; }
    if wait_for 3 more; then
        xdotool key r; sleep .5
        if ! grep -q second $T/home/.config/gtk-3.0/bookmarks && grep -q marked $T/home/.config/gtk-3.0/bookmarks; then
            ok "portal: Remove Bookmark took \"Second\" out of the bookmarks file"
        else bad "portal: after Remove Bookmark the file holds: $(tr '\n' '|' < $T/home/.config/gtk-3.0/bookmarks)"; fi
        if wait_for 3 has "^placesbar: My Recent Documents|Desktop|Home|My Computer|marked$"; then ok "portal: the bar without it"
        else bad "portal: the bar holds $(grep '^placesbar: [^ao]' $T/out | tail -n 1)"; fi
    else bad "portal: no menu on a right click on a bookmark"; fi
    stop
fi
printf 'file://%s\n' "$T/marks/second" >> $T/home/.config/gtk-3.0/bookmarks

# a folder: no bar until View > Explorer Bar > Places, remembered
if start $T/local $T/local/sub; then
    sleep 1
    if has '^placesbar: at '; then bad "folder: a places bar without places_bar"; else ok "folder: no places bar by default"; fi
    xdotool key alt+v; sleep .4; xdotool key e; sleep .4; xdotool key p
    if wait_for 3 has '^placesbar: at '; then ok "folder: View > Explorer Bar > Places shows it"
    else bad "folder: no places bar after View > Explorer Bar > Places"; fi
    grep -q '^places_bar *= *1' $T/home/.config/lhde/flxp.ini && ok "folder: places_bar = 1 written" || bad "folder: places_bar not written"
    stop
fi
if start $T/local $T/local/sub; then
    if wait_for 3 has '^placesbar: at '; then ok "folder: the bar again in the next window"; else bad "folder: places_bar = 1 not followed"; fi
    stop
fi
sed -i 's/^places_bar *=.*/places_bar =/' $T/home/.config/lhde/flxp.ini

# the Longhorn frame: no places bar
FLXP_LHWM=1; export FLXP_LHWM
if start $T/local; then
    sleep 2
    if has '^placesbar: '; then bad "longhorn: a places bar in the Longhorn frame"; else ok "longhorn: no places bar"; fi
    stop
fi
unset FLXP_LHWM

# the Open dialog, XP look: the same bar, the bookmarks after the places
B=$TOP/build/bin/flxp-filedialog
if (cd $T/local && exec "$B" --look xp --open --directory-start $T/local) > $T/out 2>&1 & P=$!; W=$(wait_window 10 --class Flxp); [ -n "$W" ]; then
    if wait_for 3 has "^placesbar: My Recent Documents|Desktop|Home|My Computer|marked|second$"; then ok "dialog: the places and the bookmarks"
    else bad "dialog: the bar holds $(grep '^placesbar: [^ao]' $T/out | tail -n 1)"; fi
    xdotool windowfocus $W 2>/dev/null
    click_entry 4
    if wait_for 3 has "^placesbar: open $T/marks/marked$"; then ok "dialog: a click on the bookmark opens it"
    else bad "dialog: no \"placesbar: open\" after a click on the bookmark"; fi
    stop
else bad "dialog: no window within 10 s"; fi

stop_xvfb
[ $fails = 0 ] && echo PASS || { echo FAIL; exit 1; }
