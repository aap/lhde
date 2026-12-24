#!/bin/sh
# mupf's tabs, under luxwm on Xvfb, driven with xdotool, what it shows read from MUPF_TRACE=1's lines (tabbar N rows, tabs
# 1 X,Y [active] LABEL [close X,Y] | 2 ... | new X,Y, tab N of M LABEL, tab closed N, M left, title, status, tocitem).
# `mupf a.pdf b.md` opens both, a tab each, the first shown and the tab bar there (hidden with one tab); the title, the
# status bar's page part and the Contents pane follow the tab shown (Ctrl+Tab, Ctrl+Shift+Tab, a click on a tab, Alt+2,
# Ctrl+Page Down); the second document is opened when its tab is first shown; Ctrl+W closes the tab shown and the bar
# goes; the last tab's Ctrl+W closes its document and leaves the window; the close button on the active tab closes it;
# flxp.ini's mupf_tabs = always shows the bar with one tab. Needs mupf (built when MuPDF is installed), Xvfb, xdotool and
# python3; prints "skip: ..." and passes without them. Usage: tests/headless/mupftabs.sh [:DISPLAY]
D=${1:-:77}
R=$(cd "$(dirname "$0")/../.." && pwd)
B=$R/build/bin/mupf
[ -x "$B" ] || { echo "skip: mupf not built (no MuPDF: docs/BUILDING.md)"; exit 0; }
for t in Xvfb xdotool python3; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
styles=$("$R/build/bin/lhde-theme" find styles 2>/dev/null)
T=$(mktemp -d); [ -n "$MUPF_KEEP" ] && echo "kept: $T"
trap '[ -n "$MUPF_KEEP" ] || rm -rf "$T"' EXIT
mkdir -p $T/home/.config/lhde $T/docs
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D MUPF_TRACE=1
[ -n "$styles" ] && export LHDE_WINDOWS=${styles%/index/styles}
unset LHDE_DATA LHDE_SETTINGS
. "$(dirname "$0")/wait.sh"
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
check() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1: expected [$2] got [$3]"; fi; }

python3 -I "$R/tests/headless/mkpdf.py" $T/docs/test.pdf || { echo "FAIL mkpdf.py could not write the PDF"; exit 1; }
printf '# Release Notes\n\nSome text.\n\n## Changes\n\nMore text.\n' > $T/docs/notes.md

start_xvfb $D -screen 0 1280x900x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
"$R/build/bin/luxwm" > $T/luxwm.log 2>&1 & PW=$!
wm_up() { xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; }
wait_for 20 wm_up || echo "note: luxwm did not announce itself"
theme=classic; [ -n "$styles" ] && [ -f "$styles/luna.msstyles" ] && theme=luna
printf '[theme]\nname = %s\n' $theme > $T/home/.config/lhde/settings.ini
xprop -root -f _LH_THEME 8u -set _LH_THEME $theme
sleep .3

traced() { grep -q "$1" $T/out.log; }
last() { grep "^$1 " $T/out.log | tail -1 | sed "s/^$1 //"; }
page_is() { last status | cut -d'|' -f2 | grep -qx "$1"; }
title_is() { [ "$(last title)" = "$1" ]; }
run() {   # run ARGS...: mupf, its window in $W
    : > $T/out.log
    "$B" "$@" >> $T/out.log 2>$T/err.log & P=$!
    W=$(wait_window 10 --classname '^mupf$')
    [ -n "$W" ] && timeout 10 xdotool windowactivate --sync $W 2>/dev/null
}
quit() {
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key alt+F4
    for i in $(seq 100); do kill -0 $P 2>/dev/null || break; sleep .1; done
    if kill -0 $P 2>/dev/null; then kill $P; bad "mupf did not exit"; fi
    wait $P 2>/dev/null; RC=$?
}
key() { timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key "$@"; }
# tab N's middle (root coordinates) from the last tabs line; the active tab's close button
tab_xy() { last tabs | tr '|' '\n' | sed -n "s/^ *$1 \([0-9]*\),\([0-9]*\).*/\1 \2/p"; }
close_xy() { last tabs | sed -n 's/.* close \([0-9]*\),\([0-9]*\).*/\1 \2/p'; }

# 1. one document: no tab bar
run $T/docs/test.pdf
if [ -z "$W" ]; then bad "no mupf window"; cat $T/err.log
else
    wait_for 10 traced "^opened 2 pages"; sleep .3
    traced "^tabbar " && bad "one document: a tab bar" || ok "one document: no tab bar"
    quit
fi

# 2. two documents from the command line: a tab each, the first shown
run $T/docs/test.pdf $T/docs/notes.md
if [ -z "$W" ]; then bad "two files: no mupf window"; cat $T/err.log
else
    wait_for 10 traced "^opened 2 pages"; wait_for 10 traced "^tabs "
    traced "^tabbar 26 rows" && ok "two documents: the tab bar (26 rows, the XP look)" || bad "no tab bar ($(last tabbar))"
    check "the first tab shown" "test.pdf - mupf" "$(last title)"
    last tabs | grep -q "^1 .* active test.pdf close .* | 2 .* notes.md | new " && ok "two tabs: test.pdf (active, its close button), notes.md, the new tab button" ||
        bad "the tabs: $(last tabs)"
    traced "^opened 1 pages Markdown" && bad "the second document opened before its tab was shown" || ok "the second tab waits to be shown"
    key F4; wait_for 10 traced "^tocitem 1 "
    check "the pane: test.pdf's outline" "Chapter One|Chapter Two" "$(grep '^tocitem' $T/out.log | tail -2 | cut -d' ' -f5- | paste -sd'|' -)"
    # Ctrl+Tab: the second tab, its document opened, the title, the page part and the pane its
    n=$(grep -c '^tocitem' $T/out.log)
    key ctrl+Tab; wait_for 10 title_is "Release Notes - mupf"
    check "Ctrl+Tab: notes.md's title" "Release Notes - mupf" "$(last title)"
    check "the trace" "2 of 2 Release Notes" "$(last tab)"
    traced "^opened 1 pages Markdown" && ok "its document opened when shown" || bad "notes.md not opened"
    wait_for 5 page_is "Page 1 of 1"
    check "the page part follows" "Page 1 of 1" "$(last status | cut -d'|' -f2)"
    more() { [ "$(grep -c '^tocitem' $T/out.log)" -gt "$n" ]; }
    wait_for 5 more
    check "the pane follows: the headings" "Release Notes|Changes" "$(grep '^tocitem' $T/out.log | tail -2 | cut -d' ' -f5- | paste -sd'|' -)"
    last tabs | grep -q "^1 .* test.pdf | 2 .* active Release Notes close " && ok "the bar: the second tab active, labelled with the H1" || bad "the bar: $(last tabs)"
    key ctrl+shift+Tab; wait_for 10 title_is "test.pdf - mupf"
    check "Ctrl+Shift+Tab: back to test.pdf" "test.pdf - mupf" "$(last title)"
    check "its page part" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    key alt+2; wait_for 10 title_is "Release Notes - mupf"
    check "Alt+2: the second tab" "Release Notes - mupf" "$(last title)"
    key ctrl+Next; wait_for 10 title_is "test.pdf - mupf"
    check "Ctrl+Page Down: round to the first" "test.pdf - mupf" "$(last title)"
    # a click on the second tab
    sleep .3; set -- $(tab_xy 2)
    if [ -n "$2" ]; then
        xdotool mousemove $1 $2 click 1
        wait_for 10 title_is "Release Notes - mupf"
        check "a click on the second tab" "Release Notes - mupf" "$(last title)"
    else bad "no place for the second tab ($(last tabs))"; fi
    # each tab keeps its page: the PDF on page 2, the Markdown tab and back
    key alt+1; wait_for 10 title_is "test.pdf - mupf"
    xdotool key Next; wait_for 10 page_is "Page 2 of 2"
    key alt+2; wait_for 10 page_is "Page 1 of 1"
    key alt+1; wait_for 10 page_is "Page 2 of 2"
    check "the PDF's tab kept its page" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    # Ctrl+W: the tab shown closed, the other shown, the bar gone
    key ctrl+w; wait_for 10 title_is "Release Notes - mupf"
    check "Ctrl+W: test.pdf's tab closed, notes.md shown" "Release Notes - mupf" "$(last title)"
    check "the trace" "1, 1 left" "$(last 'tab closed')"
    sleep .3
    xdotool search --onlyvisible --classname '^mupf$' >/dev/null && ok "the window stays" || bad "the window went"
    # the last tab: Ctrl+W closes its document, the window stays
    key ctrl+w; wait_for 10 title_is "mupf"
    check "Ctrl+W on the last tab: the document closed" "mupf" "$(last title)"
    kill -0 $P 2>/dev/null && ok "mupf still running" || bad "mupf ended"
    quit
fi

# 3. the close button on the active tab
run $T/docs/notes.md $T/docs/test.pdf
if [ -n "$W" ]; then
    wait_for 10 traced "^tabs .* close "; sleep .3
    set -- $(close_xy)
    if [ -n "$2" ]; then
        xdotool mousemove $1 $2 click 1
        wait_for 10 title_is "test.pdf - mupf"
        check "the close button: notes.md's tab closed, test.pdf shown" "test.pdf - mupf" "$(last title)"
        wait_for 10 traced "^opened 2 pages"
        traced "^opened 2 pages" && ok "test.pdf opened when shown" || bad "test.pdf not opened"
    else bad "no close button ($(last tabs))"; fi
    quit
fi

# 4. mupf_tabs = always: the bar with one tab
printf '[flxp]\nmupf_tabs = always\n' >> $T/home/.config/lhde/flxp.ini
run $T/docs/test.pdf
if [ -n "$W" ]; then
    wait_for 10 traced "^tabs "
    traced "^tabbar 26 rows" && ok "mupf_tabs = always: the bar with one tab" || bad "mupf_tabs = always: no bar"
    quit
fi

kill $PW 2>/dev/null; wait $PW 2>/dev/null
stop_xvfb
echo "$fails failed"
exit $fails
