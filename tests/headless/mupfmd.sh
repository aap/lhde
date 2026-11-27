#!/bin/sh
# mupf on a Markdown file, under luxwm on Xvfb, driven with xdotool, what it shows read from MUPF_TRACE=1's lines (opened,
# title, shown PAGE:X,Y,WxH, tocentry INDEX LEVEL PAGE Y TITLE, tocitem, linkrect PAGE X0 Y0 X1 Y1 URI). A README.md with
# front matter, an H1, a paragraph with bold and a link to other.md, a table, a fenced code block, a task list and a
# picture beside it (a magenta PNG): the title is the H1's; no page: the view white to its edges, the page as wide as the
# view (laid out to it: "flow W", W points); at 50% (laid out again: "relaid") the H1's band of the page has ink, the
# table's band its borders' grey, the picture's band magenta; the Contents pane (F4) lists the headings; a click on the link
# opens other.md in the same window and Alt+Left comes back; a heading appended to the file is laid out without a key
# pressed; the window made wider and narrower lays it out again to the view's width, at most 980 px. A long file: Page
# Down, Page Up, Down, Right, End, Home and mupdf's . j k , G g scroll it by a screen less a line, a line, to its ends,
# pressed at once after the open (the view has the focus). An outline with a branch closed (Left): a click on the last
# heading expands nothing and the pane stays on it, scrolled into the branch the pane selects its row, Ctrl+Shift+L opens
# it to the heading; the layout buttons are greyed. Pixel bands come from
# the headings' places (tocentry: points down the page, the page FW points wide). Needs mupf (built when MuPDF is
# installed), Xvfb, xdotool, python3 and ImageMagick; prints "skip: ..." and passes without them.
# Usage: tests/headless/mupfmd.sh [:DISPLAY]
D=${1:-:78}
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

$IM -size 160x80 xc:'#ff00ff' $T/docs/pic.png
cat > $T/docs/README.md <<'EOF'
---
title: front matter, not shown
---
# Markdown Test

Some **bold** text and a [link to the other file](other.md) in a paragraph.

## Table

| Name | Value |
| --- | --- |
| alpha | 1 |
| beta | 2 |

## Code

```c
int main(void) { return 0; }
```

## Tasks

- [ ] an open task
- [x] a done task

## Picture

<img src="pic.png" alt="a magenta box">

## End

The last paragraph.
EOF
printf '# Other File\n\nThe second file.\n' > $T/docs/other.md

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
title_is() { [ "$(last title)" = "$1" ]; }
key() { timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key "$@"; }
page_box() { last shown | tr ' ' '\n' | grep "^$1:" | tail -1 | sed 's/^[0-9]*://; s/[,x]/ /g'; }
entry_y() { grep "^tocentry [0-9]* [0-9]* 1 [0-9.e+-]* $1\$" $T/out.log | tail -1 | cut -d' ' -f5; }
# count FILE X0 Y0 X1 Y1 R G B TOL: the pixels of the box within TOL of the colour in each channel
count() {
    $IM "$1" -crop "$(($4 - $2))x$(($5 - $3))+$2+$3" +repage -depth 8 rgb:- | python3 -I -c '
import sys
d = sys.stdin.buffer.read(); r, g, b, t = (int(a) for a in sys.argv[1:5])
print(sum(1 for i in range(0, len(d) - 2, 3) if abs(d[i] - r) <= t and abs(d[i + 1] - g) <= t and abs(d[i + 2] - b) <= t))' $6 $7 $8 $9
}
# band NAME FROM TO R G B TOL MIN: the page's band from heading FROM to heading TO (their places, points) holds at least MIN
# such pixels
band() {
    y0=$(entry_y "$2"); y1=$(entry_y "$3")
    if [ -z "$y0" ] || [ -z "$y1" ] || [ -z "$PX" ]; then bad "$1: no place for $2 or $3"; return; fi
    a=$(python3 -I -c "print(int($PY + $y0 * $PW_ / $FW))"); b=$(python3 -I -c "print(int($PY + $y1 * $PW_ / $FW))")
    n=$(count $T/shot.png $PX $a $((PX + PW_)) $b $4 $5 $6 $7)
    if [ "$n" -ge "$8" ]; then ok "$1: $n pixels in rows $a..$b"; else bad "$1: $n pixels in rows $a..$b, wanted $8"; fi
}

: > $T/out.log
"$B" $T/docs/README.md >> $T/out.log 2>$T/err.log & P=$!
W=$(wait_window 10 --classname '^mupf$')
if [ -z "$W" ]; then bad "no mupf window"; cat $T/err.log
else
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null
    wait_for 10 traced "^opened 1 pages Markdown"
    check "opened: one page of Markdown" "1 pages Markdown" "$(last opened)"
    wait_for 5 traced "^title Markdown Test - mupf"
    check "the title is the H1" "Markdown Test - mupf" "$(last title)"
    traced "^tocentry 0 0 1 [0-9.e+-]* Markdown Test$" && ok "the outline starts with the H1" || bad "no H1 in the outline"
    traced "front matter" && bad "the front matter is in the outline" || ok "no front matter in the outline"
    traced "^watch " && ok "the file's directory is followed" || bad "no watch"
    # no page: laid out to the view's width, white to the view's edges (no frame, no grey, no shadow)
    wait_for 10 traced "^shown 1:"
    sleep .5
    set -- $(last view); VX=$1 VY=$2 VW=$3 VH=$4
    set -- $(page_box 1)
    check "the page as wide as the view" "$VW" "$3"
    import -window root $T/shot0.png
    for y in $((VY + 2)) $((VY + VH / 2)) $((VY + VH - 3)); do
        check "white at the view's left edge (row $y)" 255,255,255 "$(px $T/shot0.png $VX $y)"
        check "white at its right edge" 255,255,255 "$(px $T/shot0.png $((VX + VW - 1)) $y)"
    done
    # the whole page in view (50%: laid out again for it, the column 490 px wide): bands of it between the headings' places
    n=$(grep -c '^relaid' $T/out.log)
    key ctrl+minus ctrl+minus ctrl+minus
    relaid() { [ "$(grep -c '^relaid' $T/out.log)" -gt "$n" ]; }
    wait_for 10 relaid
    check "50%: laid out again" 1 "$(grep -c '^relaid' $T/out.log)"
    FW=$(last relaid | cut -d' ' -f3)
    sleep 1
    set -- $(page_box 1)
    if [ $# = 4 ]; then
        PX=$1 PY=$2 PW_=$3 PH=$4
        check "at 50%: the column 490 px wide" 490 "$PW_"
        check "in the middle of the view" $((VX + (VW - 490) / 2)) "$PX"
        ok "the page shown at $3x$4"
        import -window root $T/shot.png
        band "the H1's ink" "Markdown Test" "Table" 31 35 40 60 40
        band "the table's borders" "Table" "Code" 209 217 224 14 24
        band "the code block's grey" "Code" "Tasks" 246 248 250 2 400
        band "the picture" "Picture" "End" 255 0 255 8 1000
        n=$(count $T/shot.png $PX $(python3 -I -c "print(int($PY + $(entry_y Table) * $PW_ / $FW))") $((PX + PW_)) $(python3 -I -c "print(int($PY + $(entry_y Picture) * $PW_ / $FW))") 255 0 255 8)
        check "no grey beside the column" 255,255,255 "$(px $T/shot.png $((VX + 2)) $((VY + VH / 2)))"
        check "no magenta between the table and the picture" 0 "$n"
    else bad "the page never shown"; fi
    # the Contents pane: the headings
    key F4
    wait_for 10 traced "^tocitem 5 "
    for h in "Markdown Test" Table Code Tasks Picture End; do
        traced "^tocitem [0-9]* [0-9]* [0-9]* $h\$" && ok "the Contents pane lists $h" || bad "the Contents pane lacks $h"
    done
    key F4
    sleep .5
    # the link to other.md: opened in this window, Alt+Left back
    set -- $(grep '^linkrect 1 .* other.md$' $T/out.log | tail -1)
    set -- $(page_box 1) $3 $4 $5 $6
    if [ $# = 8 ]; then
        LX=$(python3 -I -c "print(int($1 + ($5 + $7) / 2 * $3 / $FW))"); LY=$(python3 -I -c "print(int($2 + ($6 + $8) / 2 * $3 / $FW))")
        xdotool mousemove $LX $LY click 1
        wait_for 10 traced "^title Other File - mupf"
        check "the link opens other.md here" "Other File - mupf" "$(last title)"
        key alt+Left
        wait_for 10 title_is "Markdown Test - mupf"
        check "Alt+Left: back to the README" "Markdown Test - mupf" "$(last title)"
    else bad "no link to other.md traced"; fi
    # a heading appended: laid out again on its own
    wait_for 10 traced "^restored"
    printf '\n## Appended Later\n\nWritten while mupf shows the file.\n' >> $T/docs/README.md
    wait_for 10 traced "^tocentry [0-9]* 1 1 [0-9.e+-]* Appended Later$"
    traced "^tocentry [0-9]* 1 1 [0-9.e+-]* Appended Later$" && ok "a heading written to the file appears" || bad "the file's change not shown"
    check "the title stays" "Markdown Test - mupf" "$(last title)"
    # the window wider, then narrower: laid out again to the view (Actual Size: at most GitHub's 980 px)
    key ctrl+1; sleep .5
    for w in 1180 700; do
        n=$(grep -c '^relaid' $T/out.log)
        xdotool windowsize --sync $W $w 640 2>/dev/null
        wait_for 10 relaid; sleep .5
        set -- $(last view)
        want=$3; [ "$want" -gt 980 ] && want=980
        traced "^rendered 1 ${want}x" && ok "$w px wide: rendered again $want px wide" || bad "$w px wide: no rendered line $want px wide ($(last rendered))"
    done
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key alt+F4
    for i in $(seq 100); do kill -0 $P 2>/dev/null || break; sleep .1; done
    if kill -0 $P 2>/dev/null; then kill $P; bad "mupf did not exit"; fi
    wait $P 2>/dev/null; check "Alt+F4: mupf exits" 0 $?
fi

# the keys in a reflowable document (no page to step through: a screen, a line, the top and the bottom), at once after the
# open, nothing clicked (the view has the focus); mupdf's , . j k g G as well
python3 -I -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("# A Long File\n\n")
    for i in range(150): f.write("Paragraph %d of the long file, a line or two of text to make the column tall.\n\n" % i)' $T/docs/long.md
: > $T/out.log
"$B" $T/docs/long.md >> $T/out.log 2>$T/err.log & P=$!
W=$(wait_window 10 --classname '^mupf$')
if [ -z "$W" ]; then bad "long.md: no mupf window"
else
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null
    wait_for 10 traced "^shown 1:"
    sleep .5
    set -- $(last view); VH=$4
    sy() { last scroll | cut -d' ' -f2; }
    ph() { last scroll | cut -d' ' -f4; }
    scrolled_to() { [ "$(sy)" = "$1" ]; }
    check "at the top" 0 "$(sy)"
    xdotool key Next; wait_for 5 scrolled_to $((VH - 40))
    check "Page Down: a screen less a line ($VH - 40)" $((VH - 40)) "$(sy)"
    xdotool key Next; wait_for 5 scrolled_to $((2 * (VH - 40)))
    check "Page Down again" $((2 * (VH - 40))) "$(sy)"
    xdotool key Prior; wait_for 5 scrolled_to $((VH - 40))
    check "Page Up" $((VH - 40)) "$(sy)"
    xdotool key Down; wait_for 5 scrolled_to $((VH))
    check "Down: a line" $VH "$(sy)"
    xdotool key Right; wait_for 5 scrolled_to $((2 * VH - 40))
    check "Right: a screen" $((2 * VH - 40)) "$(sy)"
    xdotool key End; wait_for 5 scrolled_to $(($(ph) - VH))
    check "End: the bottom" $(($(ph) - VH)) "$(sy)"
    xdotool key Home; wait_for 5 scrolled_to 0
    check "Home: the top" 0 "$(sy)"
    xdotool key period; wait_for 5 scrolled_to $((VH - 40))
    check "mupdf's .: a screen" $((VH - 40)) "$(sy)"
    xdotool key j; wait_for 5 scrolled_to $VH
    check "j: a line down" $VH "$(sy)"
    xdotool key k comma; wait_for 5 scrolled_to 0
    check "k and ,: back to the top" 0 "$(sy)"
    xdotool key G; wait_for 5 scrolled_to $(($(ph) - VH))
    check "G: the bottom" $(($(ph) - VH)) "$(sy)"
    xdotool key g; wait_for 5 scrolled_to 0
    check "g: the top" 0 "$(sy)"
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key alt+F4
    for i in $(seq 100); do kill -0 $P 2>/dev/null || break; sleep .1; done
    kill -0 $P 2>/dev/null && { kill $P; bad "long.md: mupf did not exit"; }
    wait $P 2>/dev/null
fi

# the Contents pane: a click on an entry goes there and expands nothing (the last heading, which cannot be scrolled to the
# view's top, stays the one selected: the heading above it, in a branch closed by Left, was selected and its branch opened
# before); scrolled into the closed branch the pane selects the branch's row (locate on); Ctrl+Shift+L opens it and selects
# the heading; the layout buttons are greyed (a column of text has no page layouts)
python3 -I -c '
import sys
with open(sys.argv[1], "w") as f:
    f.write("# Intro\n\n")
    for i in range(40): f.write("Intro paragraph %d, some text to make it long.\n\n" % i)
    f.write("## Details\n\n")
    for i in range(40): f.write("Details paragraph %d, some text to make it long.\n\n" % i)
    f.write("# Last\n\nThe end.\n")' $T/docs/outline.md
: > $T/out.log
"$B" $T/docs/outline.md >> $T/out.log 2>$T/err.log & P=$!
W=$(wait_window 10 --classname '^mupf$')
if [ -z "$W" ]; then bad "outline.md: no mupf window"
else
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null
    wait_for 10 traced "^shown 1:"
    key F4; wait_for 10 traced "^tocitem 2 "
    set -- $(grep '^tocitem 0 ' $T/out.log | tail -1)
    xdotool mousemove $3 $4 click 1; wait_for 5 traced "^toc go Intro"
    xdotool key Left; wait_for 5 traced "^toc collapsed Intro"
    traced "^toc collapsed Intro" && ok "Left in the tree closes Intro" || bad "Left did not close Intro"
    # Last is now on the row under Intro, where Details was
    x=$(grep '^tocitem 2 ' $T/out.log | tail -1 | cut -d' ' -f3); y=$(grep '^tocitem 1 ' $T/out.log | tail -1 | cut -d' ' -f4)
    echo "click" >> $T/out.log
    xdotool mousemove $x $y click 1; wait_for 5 traced "^toc go Last"; sleep .5
    traced "^toc go Last" && ok "a click on Last goes there" || bad "the click on Last went nowhere"
    after() { sed -n '/^click$/,$p' $T/out.log | grep -c "$1"; }
    check "and expands nothing" 0 "$(after '^toc expanded')"
    check "the pane does not follow to the heading above" 0 "$(after '^toc follows 1 Details')"
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null
    set -- $(last view); xdotool mousemove $(($1 + $3 / 2)) $(($2 + $4 / 2)) click 1; xdotool key Prior Prior
    wait_for 5 traced "^toc follows 1 Details (shown 0 Intro)"
    traced "^toc follows 1 Details (shown 0 Intro)" && ok "in the closed branch: Intro's row selected" || bad "no follow to Intro's row ($(last 'toc follows'))"
    check "Locate in Contents has somewhere to go" on "$(last locate)"
    check "still nothing expanded" 0 "$(after '^toc expanded')"
    key ctrl+shift+l; wait_for 5 traced "^toc located 1 Details"
    traced "^toc located 1 Details" && ok "Ctrl+Shift+L: Details located" || bad "Ctrl+Shift+L located nothing"
    traced "^tocitem 1 .* Details$" && ok "its row shown" || bad "Details' row not shown"
    check "nothing left to locate" off "$(last locate)"
    check "the layout buttons greyed" "-----" "$(last layoutbar | tr ' ' '\n' | sed 's/^[0-9]*,[0-9]*//' | paste -sd '')"
    timeout 10 xdotool windowactivate --sync $W 2>/dev/null; xdotool key alt+F4
    for i in $(seq 100); do kill -0 $P 2>/dev/null || break; sleep .1; done
    kill -0 $P 2>/dev/null && { kill $P; bad "outline.md: mupf did not exit"; }
    wait $P 2>/dev/null
fi

kill $PW 2>/dev/null; wait $PW 2>/dev/null
stop_xvfb
echo "$fails failed"
exit $fails
