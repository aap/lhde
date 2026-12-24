#!/bin/sh
# mupf under luxwm on Xvfb, driven with xdotool, what it shows read from MUPF_TRACE=1's lines (mapped, opened, rendered,
# shown PAGE:X,Y,WxH, status MESSAGE|PAGE|ZOOM, toc, tocitem INDEX X Y TITLE, match, exit). A PDF written by
# tests/headless/mkpdf.py (two pages, an outline of two chapters, a link, a black box): the first page is rendered with
# ink where the box is and white beside it; Page Down shows page 2; Home page 1; mupdf's keys (. , 2g g - W / n) do as
# mupdf's; a click on the link goes to page 2 and Alt+Left back; the status bar's next arrow goes to page 2 and its number, clicked and typed, to page 1; the search for
# "lantern" finds its 4 hits (Match 1 of 4), F3 goes to the second; the PDF written again is reloaded on its page; F4 shows the Contents pane with both chapters and a click on "Chapter One" goes to page 1; the pane's choice is in mupf.ini after Alt+F4, and
# the window comes back with the pane shown; with a closed branch in the outline (mkpdf.py --nested) the pane shows the
# section the page is in by its chapter's row, a click expands nothing, the pane's Locate button opens the way to the
# section; Ctrl+6 .. Ctrl+9 and Ctrl+5 and the status bar's layout buttons set the page layout and the cover page; a file that is not a document gives a message box, not a crash; a protected
# copy (mutool's encryption, when mutool is installed) asks for its password, again after a wrong one, and opens. The view
# (view X Y W H, scroll SX SY PW PH): at 50% the page is in the middle of the view across; at the end the wheel and a drag
# go no further; the middle button held and moved scrolls toward the pointer, clicked it stays on until a click, its origin
# mark drawn where it began, in a step of a few pixels every 16 ms (none more than 50 ms apart), and Ctrl+G ends it without
# opening Go To Page. A Typst source (when typst is installed) shows its PDF, a failed compile its diagnostics and the last good
# PDF, the next good one reloads it on its page, and typst ends with mupf. A HOME and XDG directories of its own. Needs mupf (built when MuPDF is installed), Xvfb, xdotool,
# python3 and ImageMagick; prints "skip: ..." and passes without them. Usage: tests/headless/mupf.sh [:DISPLAY]
D=${1:-:79}
R=$(cd "$(dirname "$0")/../.." && pwd)
B=$R/build/bin/mupf
[ -x "$B" ] || { echo "skip: mupf not built (no MuPDF: docs/BUILDING.md)"; exit 0; }
IM=convert; command -v magick >/dev/null 2>&1 && IM=magick
for t in Xvfb xdotool python3 import $IM; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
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
px() { $IM "$1" -format '%[fx:int(255*p{'"$2"','"$3"'}.r)],%[fx:int(255*p{'"$2"','"$3"'}.g)],%[fx:int(255*p{'"$2"','"$3"'}.b)]' info:; }
expect() {   # expect NAME FILE X Y R,G,B
    got=$(px "$2" "$3" "$4")
    if [ "$got" = "$5" ]; then ok "$1: ($3,$4) $got"; else bad "$1: ($3,$4) expected $5 got $got"; fi
}

python3 -I "$R/tests/headless/mkpdf.py" $T/docs/test.pdf || { echo "FAIL mkpdf.py could not write the PDF"; exit 1; }
printf 'not a document\0\1\2\3' > $T/docs/broken.pdf

start_xvfb $D -screen 0 1280x900x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
"$R/build/bin/luxwm" > $T/luxwm.log 2>&1 & PW=$!
wm_up() { xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; }
wait_for 20 wm_up || echo "note: luxwm did not announce itself"
theme=classic; [ -n "$styles" ] && [ -f "$styles/luna.msstyles" ] && theme=luna
printf '[theme]\nname = %s\n' $theme > $T/home/.config/lhde/settings.ini
xprop -root -f _LH_THEME 8u -set _LH_THEME $theme
sleep .3

traced() { grep -q "$1" $T/out.log; }                         # a trace line matching
traced_n() { [ "$(grep -c "$1" $T/out.log)" -ge "$2" ]; }        # at least N of them
last() { grep "^$1 " $T/out.log | tail -1 | sed "s/^$1 //"; }  # the last trace line of a kind
page_is() { last status | cut -d'|' -f2 | grep -qx "$1"; }
message_is() { last status | cut -d'|' -f1 | grep -qx "$1"; }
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
# the box of page N as last shown, in root coordinates: "X Y W H"
page_box() { last shown | tr ' ' '\n' | grep "^$1:" | tail -1 | sed 's/^[0-9]*://; s/[,x]/ /g'; }

# 1. the document: the first page rendered, ink where the black box is
run $T/docs/test.pdf
if [ -z "$W" ]; then bad "no mupf window"; cat $T/err.log
else
    wait_for 10 traced "^opened 2 pages"
    check "opened: two pages" "2 pages PDF 1.4" "$(last opened)"
    check "the title names the file" "test.pdf - mupf" "$(last title)"
    wait_for 10 traced "^shown 1:"
    set -- $(page_box 1)
    if [ $# = 4 ]; then
        ok "page 1 rendered at $3x$4"
        sleep .3
        import -window root $T/shot1.png
        # the box: 200 pt square in the middle of the Letter page; white a tenth in from the top left
        expect "ink in the middle of page 1" $T/shot1.png $(($1 + $3 / 2)) $(($2 + $4 / 2)) 0,0,0
        expect "white paper near its corner" $T/shot1.png $(($1 + $3 / 10)) $(($2 + $4 / 10)) 255,255,255
        LX=$(($1 + $3 * 100 / 612)); LY=$(($2 + $4 * 166 / 792))   # the link: "Go to page two"
    else bad "page 1 never shown"; fi
    check "the status bar: page 1 of 2" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    # 2. pages
    key Next; wait_for 10 page_is "Page 2 of 2"; check "Page Down: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    wait_for 10 traced "^shown.* 2:"
    traced "^rendered 2 " && ok "page 2 rendered" || bad "page 2 not rendered"
    key Home; wait_for 10 page_is "Page 1 of 2"; check "Home: page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    # mupdf's keys: . and , the next and previous page, 2g page 2, g page 1, - zoom out and W fit width again
    zoom_now() { last status | cut -d'|' -f3; }
    z0=$(zoom_now)
    key period; wait_for 10 page_is "Page 2 of 2"; check "mupdf's .: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    key comma; wait_for 10 page_is "Page 1 of 2"; check "mupdf's ,: page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    key 2 g; wait_for 10 page_is "Page 2 of 2"; check "mupdf's 2g: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    key g; wait_for 10 page_is "Page 1 of 2"; check "mupdf's g: page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    key minus; sleep .5
    [ "$(zoom_now)" != "$z0" ] && ok "mupdf's -: zoomed out to $(zoom_now)" || bad "mupdf's - did not zoom out ($z0)"
    key W; sleep .5; check "mupdf's W: Fit Width again" "$z0" "$(zoom_now)"
    if [ -n "$LX" ]; then
        sleep .3
        xdotool mousemove $LX $LY click 1
        wait_for 10 page_is "Page 2 of 2"; check "a click on the link: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
        key alt+Left; wait_for 10 page_is "Page 1 of 2"; check "Alt+Left: back to page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    fi
    # the status bar's page part (pagenav PREVX PREVY TEXTX TEXTY NEXTX NEXTY from the window's top left): the next
    # arrow goes to page 2, a click on the text makes the number an edit, 1 and Return go to page 1
    geo=$(xwininfo -id $W)
    CX=$(echo "$geo" | sed -n 's/.*Absolute upper-left X: *//p'); CY=$(echo "$geo" | sed -n 's/.*Absolute upper-left Y: *//p')
    set -- $(grep '^pagenav [0-9]' $T/out.log | tail -1)
    if [ $# = 7 ] && [ -n "$CX" ]; then
        xdotool mousemove $((CX + $6)) $((CY + $7)) click 1
        wait_for 10 page_is "Page 2 of 2"; check "the status bar's next arrow: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
        traced "^pagenav next" && ok "the arrow's trace" || bad "no pagenav next"
        xdotool mousemove $((CX + $4)) $((CY + $5)) click 1
        wait_for 10 traced "^page edit"
        traced "^page edit" && ok "a click on the page part's text: the number as an edit" || bad "no page edit"
        xdotool key ctrl+a; xdotool type 1; xdotool key Return
        wait_for 10 page_is "Page 1 of 2"; check "1, Return in the page edit: page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
        xdotool mousemove $((CX + $2)) $((CY + $3)) click 1; sleep .5   # page 1: the previous arrow is greyed and does nothing
        check "the previous arrow at page 1: still page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    else bad "the status bar's page part: no pagenav trace ($*)"; fi
    # 3. the search
    key ctrl+f; xdotool type --delay 20 lantern; xdotool key Return
    wait_for 10 message_is "Match 1 of 4"
    check "the search: 4 hits, the first shown" "Match 1 of 4" "$(last status | cut -d'|' -f1)"
    key F3; wait_for 10 message_is "Match 2 of 4"
    check "F3: the second" "Match 2 of 4" "$(last status | cut -d'|' -f1)"
    check "on page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    # mupdf's / focuses the Find box (a new word typed and Return searches for it), n the next match
    key Escape; sleep .2; key slash; xdotool type --delay 20 page; xdotool key Return
    wait_for 10 grep -q "^search page$" $T/out.log
    traced "^search page$" && ok "mupdf's /: the Find box takes the word" || bad "/ did not focus the Find box"
    key Escape; sleep .2
    n=$(grep -c "^match " $T/out.log); key n; sleep .5
    [ "$(grep -c "^match " $T/out.log)" -gt "$n" ] && ok "mupdf's n: the next match" || bad "n did not go to the next match"
    # the file written again (as typst watch or latexmk write it): opened again on its own, the page kept
    key 2 g; wait_for 10 page_is "Page 2 of 2"
    sleep 1   # (a new mtime)
    python3 -I "$R/tests/headless/mkpdf.py" $T/docs/test.pdf
    wait_for 10 traced "^restored "
    traced "^reload .*test.pdf" && ok "the PDF written again: reloaded" || bad "the PDF written again: no reload"
    check "the reload keeps page 2" "page 2" "$(last restored | sed 's/.* page/page/')"
    # 4. the Contents pane
    key F4
    wait_for 10 traced "^tocitem 0 "
    check "F4: the pane shown" "shown" "$(last contents)"
    check "the outline's entries" "Chapter One|Chapter Two" "$(grep '^tocitem' $T/out.log | tail -2 | cut -d' ' -f5- | paste -sd'|' -)"
    set -- $(grep '^tocitem 0 ' $T/out.log | tail -1)
    if [ -n "$3" ]; then
        xdotool mousemove $3 $4 click 1
        wait_for 10 page_is "Page 1 of 2"
        check "a click on Chapter One: page 1" "Page 1 of 2" "$(last status | cut -d'|' -f2)"
    fi
    import -window root $T/shot2.png
    [ -n "$MUPF_SHOT" ] && cp $T/shot2.png "$MUPF_SHOT"
    quit
    check "Alt+F4: mupf exits" 0 $RC
    traced "^exit" && ok "the trace's exit line" || bad "no exit line"
    grep -q '^contents *= *1' $XDG_STATE_HOME/lhde/mupf.ini && ok "mupf.ini remembers the pane" || bad "mupf.ini: $(cat $XDG_STATE_HOME/lhde/mupf.ini 2>&1)"
    # 5. again: the pane comes back
    run $T/docs/test.pdf
    wait_for 10 traced "^tocitem 0 "
    traced "^tocitem 0 " && ok "the next window shows the pane" || bad "the pane did not come back"
    # 5b. the view: at 50% the page narrower than the view, in its middle (mupdf's); the scroll range the pages and their
    # margin, so at the end the wheel and a drag go no further
    key F4; wait_for 5 traced "^contents hidden"   # (the keys to the view, not to the pane's tree)
    zooms() { [ "$(grep -c '^zoom' $T/out.log)" -ge "$1" ]; }
    n=$(($(grep -c '^zoom' $T/out.log) + 3))
    key ctrl+minus ctrl+minus ctrl+minus   # Fit Width (93%), 75%, 67%, 50%
    wait_for 10 zooms $n
    check "three steps out: 50%" "50%" "$(last zoom)"
    sleep .5
    set -- $(last view); VX=$1 VY=$2 VW=$3 VH=$4
    set -- $(page_box 1)
    if [ $# = 4 ] && [ -n "$VW" ]; then
        want=$((VX + (VW - $3) / 2)); d=$(($1 - want)); [ $d -lt 0 ] && d=$((-d))
        [ $d -le 1 ] && ok "centred: page 1 at x $1, (view width - page width) / 2 is $want" || bad "not centred: page 1 at x $1, wanted $want"
    else bad "no view or page box at 50% ($*)"; fi
    MX=$((VX + VW / 2)); MY=$((VY + VH / 2))
    key End; sleep .5
    S0=$(last scroll)
    set -- $S0
    check "End: at the bottom of the plane" $(($4 - VH)) "$2"
    xdotool mousemove $MX $MY click 5 click 5 click 5; sleep .5
    check "End, then the wheel down: no further" "$S0" "$(last scroll)"
    xdotool mousemove $MX $MY mousedown 1; sleep .1; xdotool mousemove $((MX - 150)) $((MY - 200)); sleep .1
    xdotool mousemove $((MX - 300)) $((MY - 250)); sleep .1; xdotool mouseup 1; sleep .5
    check "a drag up and across past the edge: no further" "$S0" "$(last scroll)"
    # the middle button: held and moved 60 px down, the view scrolls down until it comes up (Firefox's autoscroll)
    key Home; sleep .5
    y0=$(last scroll | cut -d' ' -f2)
    xdotool mousemove $MX $MY mousedown 2; sleep .1; xdotool mousemove $MX $((MY + 30)); sleep .1
    xdotool mousemove $MX $((MY + 60)); sleep .5; xdotool mouseup 2
    wait_for 5 traced "^autoscroll off"; sleep .2
    y1=$(last scroll | cut -d' ' -f2)
    [ "$y1" -gt "$y0" ] 2>/dev/null && ok "the middle button held and moved down: scrolled from $y0 to $y1" || bad "autoscroll: from $y0 to $y1"
    traced "^autoscroll sticky" && bad "a drag with the middle button left it on" || ok "the button up after a move ends it"
    sleep .3; y2=$(last scroll | cut -d' ' -f2)
    check "and nothing scrolls after it" "$y1" "$y2"
    # clicked without moving: it stays on, the pointer steers it, a click ends it
    key Home; sleep .5
    xdotool mousemove $MX $MY click 2
    wait_for 5 traced "^autoscroll sticky"
    traced "^autoscroll sticky" && ok "a middle click: autoscroll stays on" || bad "a middle click did not leave autoscroll on"
    y0=$(last scroll | cut -d' ' -f2)
    xdotool mousemove $MX $((MY + 60)); sleep .5
    y1=$(last scroll | cut -d' ' -f2)
    [ "$y1" -gt "$y0" ] 2>/dev/null && ok "a later motion scrolls: from $y0 to $y1" || bad "the sticky autoscroll did not scroll: $y0 to $y1"
    # the origin mark where the button went down, its dark dot in the middle, gone when the mode ends (the screenshot holds
    # the X server for 50 ms or more, so the steps are judged before it: the marker line in the log)
    echo "screenshot" >> $T/out.log
    import -window root $T/auto1.png
    expect "the origin mark's dot where the click was" $T/auto1.png $MX $MY 48,48,48
    # the steps (autoscroll step TICK DX,DY SX,SY): a step a timer tick (16 ms), none more than 50 ms after the one before,
    # a few pixels each (8 or 9 at 60 px from the mark), no leap
    steps=$(sed -n '/^autoscroll sticky/,/^screenshot$/p' $T/out.log | grep '^autoscroll step' | awk '
        { split($4, d, ","); if (n++) { g = $3 - t; if (g > gap) gap = g; sum += g } t = $3; if (d[2] > big) big = d[2] }
        END { if (n > 1) printf "%d %d %d %d", n, sum / (n - 1), gap, big }')
    set -- $steps
    [ -n "$4" ] && [ $2 -ge 12 ] && [ $2 -le 24 ] && [ $3 -le 50 ] && [ $4 -le 20 ] &&
        ok "the steps are regular: $1 steps, $2 ms apart on average, at most $3 ms, at most $4 px" ||
        bad "the steps are not regular (steps, mean ms, largest gap ms, largest px): ${steps:-none}"
    xdotool click 1; sleep .3
    check "a click ends it" 2 "$(grep -c '^autoscroll off' $T/out.log)"
    import -window root $T/auto2.png
    got=$(px $T/auto2.png $MX $MY); [ "$got" != 48,48,48 ] && ok "the mark is gone: ($MX,$MY) $got" || bad "the mark stayed"
    # an accelerator's key ends it as well and does nothing else: Ctrl+G opens no Go To Page
    xdotool mousemove $MX $MY click 2
    wait_for 5 traced_n "^autoscroll sticky" 2
    key ctrl+g; sleep .5
    check "Ctrl+G ends it" 3 "$(grep -c '^autoscroll off' $T/out.log)"
    if xdotool search --name '^Go To Page$' >/dev/null 2>&1; then bad "Ctrl+G opened Go To Page"; key Escape; sleep .3
    else ok "and opened nothing"; fi
    quit
fi

# 5c. the outline with a closed branch (mkpdf.py --nested: Section One.One under Chapter One, halfway down page 1): the pane
# shows the section by its chapter's row and expands nothing, a click on Chapter Two goes there and expands nothing, the
# pane's Locate button opens the chapter and selects the section; the page layouts by their keys (Ctrl+6 .. Ctrl+9, Ctrl+5
# the cover page) and by the status bar's buttons (layoutbar X,Y[*][-] from the window's top left: * pressed, - greyed)
python3 -I "$R/tests/headless/mkpdf.py" --nested $T/docs/nested.pdf
run $T/docs/nested.pdf
if [ -n "$W" ]; then
    wait_for 10 traced "^shown 1:"; sleep .3
    traced "^tocitem 2 " || { key F4; wait_for 10 traced "^tocitem 2 "; }
    check "the closed branch: the chapters' rows alone" "Chapter One|Chapter Two" "$(grep '^tocitem' $T/out.log | tail -2 | cut -d' ' -f5- | paste -sd'|' -)"
    wait_for 5 traced "^toc follows 1 Section One.One (shown 0 Chapter One)"
    traced "^toc follows 1 Section One.One (shown 0 Chapter One)" && ok "page 1: the section, shown by its chapter's row" ||
        bad "page 1: no follow to Chapter One's row ($(last 'toc follows'))"
    traced "^toc expanded" && bad "the branch was opened" || ok "the branch stays closed"
    check "Locate has somewhere to go" on "$(last locate)"
    set -- $(grep '^tocitem 2 ' $T/out.log | tail -1)
    xdotool mousemove $3 $4 click 1
    wait_for 10 page_is "Page 2 of 2"
    check "a click on Chapter Two: page 2" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
    traced "^toc expanded" && bad "the click opened a branch" || ok "the click opened nothing"
    set -- $(last view); xdotool mousemove $(($1 + $3 / 2)) $(($2 + $4 / 2)) click 1   # (the keys to the pages)
    key Home; wait_for 10 page_is "Page 1 of 2"; sleep .3
    set -- $(last locatebutton)
    xdotool mousemove $1 $2 click 1
    wait_for 5 traced "^toc located 1 Section One.One"
    traced "^toc located 1 Section One.One" && ok "the pane's Locate button: the section located" || bad "the Locate button located nothing"
    traced "^tocitem 1 .* Section One.One$" && ok "its row shown" || bad "the section's row not shown"
    check "nothing left to locate" off "$(last locate)"
    # the layouts' keys
    marks() { last layoutbar | tr ' ' '\n' | sed 's/^[0-9]*,[0-9]*//; s/^$/./' | tr -d '\n'; }
    marks_are() { [ "$(marks)" = "$1" ]; }
    key ctrl+6; wait_for 5 marks_are "*...-"; check "Ctrl+6: Single Page" "*...-" "$(marks)"
    key ctrl+8; wait_for 5 marks_are "..*.."; check "Ctrl+8: Facing (the cover page enabled)" "..*.." "$(marks)"
    key ctrl+5; wait_for 5 marks_are "..*.*"; check "Ctrl+5: Show Cover Page" "..*.*" "$(marks)"
    key ctrl+9; wait_for 5 marks_are "...**"; check "Ctrl+9: Continuous - Facing" "...**" "$(marks)"
    key ctrl+5; wait_for 5 marks_are "...*."; check "Ctrl+5 again: no cover page" "...*." "$(marks)"
    key ctrl+7; wait_for 5 marks_are ".*..-"; check "Ctrl+7: Continuous" ".*..-" "$(marks)"
    check "the trace: layout 1" 1 "$(last layout)"
    # the status bar's buttons
    geo=$(xwininfo -id $W)
    CX=$(echo "$geo" | sed -n 's/.*Absolute upper-left X: *//p'); CY=$(echo "$geo" | sed -n 's/.*Absolute upper-left Y: *//p')
    btn() { last layoutbar | cut -d' ' -f$1 | sed 's/[*-]*$//'; }
    xy=$(btn 3); xdotool mousemove $((CX + ${xy%,*})) $((CY + ${xy#*,})) click 1
    wait_for 5 marks_are "..*.."; check "the Facing button" "..*.." "$(marks)"
    xy=$(btn 5); xdotool mousemove $((CX + ${xy%,*})) $((CY + ${xy#*,})) click 1
    wait_for 5 marks_are "..*.*"; check "the cover page button" "..*.*" "$(marks)"
    xy=$(btn 1); xdotool mousemove $((CX + ${xy%,*})) $((CY + ${xy#*,})) click 1
    wait_for 5 marks_are "*...-"; check "the Single Page button (the cover page greyed)" "*...-" "$(marks)"
    xy=$(btn 5); xdotool mousemove $((CX + ${xy%,*})) $((CY + ${xy#*,})) click 1; sleep .5
    check "the greyed cover page button does nothing" "*...-" "$(marks)"
    [ -n "$MUPF_STATUS_SHOT" ] && import -window $W "$MUPF_STATUS_SHOT"
    key ctrl+8 ctrl+5 ctrl+7; wait_for 5 marks_are ".*..-"   # (Continuous without the cover page, for the next windows)
    quit
fi

# 6. not a document: a message box, mupf alive
run $T/docs/broken.pdf
if [ -n "$W" ]; then
    wait_for 10 traced "^failed "
    traced "^failed " && ok "a broken file: failed ($(last failed | cut -c1-60))" || bad "a broken file: no failure"
    MB=$(wait_window 10 --name '^mupf$')
    [ -n "$MB" ] && ok "a message box says so" || bad "no message box"
    [ -n "$MB" ] && { timeout 10 xdotool windowactivate --sync $MB 2>/dev/null; xdotool key Return; }
    kill -0 $P 2>/dev/null && ok "mupf still running" || bad "mupf ended"
    quit
fi

# 7. a protected document (mutool's encryption, when mutool is there): the Password dialog, a wrong one asks again, the
# right one opens it
if command -v mutool >/dev/null 2>&1 && mutool clean -E aes-128 -U lantern -O owner $T/docs/test.pdf $T/docs/locked.pdf 2>/dev/null; then
    run $T/docs/locked.pdf
    if [ -n "$W" ]; then
        wait_for 10 traced "^password asked"
        traced "^password asked" && ok "a protected document asks for its password" || bad "no Password dialog"
        PD=$(wait_window 10 --name '^Password$')
        if [ -n "$PD" ]; then
            timeout 10 xdotool windowactivate --sync $PD 2>/dev/null; xdotool type x; xdotool key Return
            wait_for 10 traced "^password asked again"
            traced "^password asked again" && ok "a wrong password asks again" || bad "a wrong password did not ask again"
            PD=$(wait_window 10 --name '^Password$')
            timeout 10 xdotool windowactivate --sync $PD 2>/dev/null; xdotool type lantern; xdotool key Return
            wait_for 10 traced "^opened 2 pages"
            traced "^opened 2 pages" && ok "the right password opens it" || bad "the password did not open it"
        else bad "no Password window"; fi
        quit
    fi
else
    echo "skip the protected document: no mutool"
fi

# 8. a Typst source (when typst is installed): shown as the PDF typst watch makes of it; a compile that fails shows its
# diagnostics and leaves the last good PDF; the next good one reloads it where the view was; the compiler ends with mupf
if command -v typst >/dev/null 2>&1; then
    printf '= Typst Test\n\n#lorem(300)\n\n#pagebreak()\n= Second\n\n#lorem(300)\n' > $T/docs/t.typ
    run $T/docs/t.typ
    if [ -n "$W" ]; then
        wait_for 15 traced "^opened 2 pages"
        traced "^compile typst " && ok "t.typ: typst watch runs" || bad "t.typ: no compiler ($(last compile))"
        traced "^opened 2 pages" && ok "t.typ: its PDF shown" || bad "t.typ: no PDF opened"
        check "the title is the source's" "t.typ - mupf" "$(last title)"
        key Next; wait_for 10 page_is "Page 2 of 2"
        printf '= Typst Test\n\n#lorem(300) #oops(\n' > $T/docs/t.typ
        wait_for 10 traced "^compile failed "
        traced "^compile failed " && ok "an error: the compile fails" || bad "an error: no failed compile"
        wait_for 5 message_is "typst: compiled with errors (the last good document is shown)"
        check "the status bar says so" "typst: compiled with errors (the last good document is shown)" "$(last status | cut -d'|' -f1)"
        check "the last good PDF stays" "Page 2 of 2" "$(last status | cut -d'|' -f2)"
        printf '= Typst Test\n\n#lorem(300)\n\n#pagebreak()\n= Second Again\n\n#lorem(300)\n' > $T/docs/t.typ
        t0=$(date +%s%N)
        wait_for 10 traced "^restored "
        t1=$(date +%s%N)
        traced "^restored .* page 2" && ok "fixed: reloaded at page 2 ($(( (t1 - t0) / 1000000 )) ms from the write)" || bad "fixed: not reloaded at page 2 ($(last restored))"
        quit
        sleep .3
        pgrep -f "typst .*watch .*$T/docs/t.typ" > /dev/null && bad "typst watch outlived mupf" || ok "typst watch ended with mupf"
        ls -d $XDG_STATE_HOME/lhde/mupf-* > /dev/null 2>&1 && bad "the compiler's directory stayed" || ok "the compiler's directory removed"
    fi
else
    echo "skip the Typst source: no typst"
fi

kill $PW 2>/dev/null; wait $PW 2>/dev/null
stop_xvfb
echo "$fails failed"
exit $fails
