#!/bin/sh
# The XP-extended look (docs/USAGE.md "The XP-extended look"): flxp under luna with flxp.ini's look = xpx and no window manager
# shows the places pane at the left in the shellstyle's section colour, the details pane across the bottom (the selected
# item's name and size in it, the band's gradient light in the middle) and no status bar; Win+X expands the pane (126 rows);
# the toolbar's Views drop-down is the slider menu and its Large Icons gives Icons at 96 px; without the key the XP look as
# before (the status bar, XP's Details view). FLXP_TRACE_LOOK and FLXP_TRACE_DETAILS say where the panes are and what the
# band shows; the pixels are read with import. A HOME of its own. Needs Xvfb, xdotool and ImageMagick (the colours: luna
# imported; without it they are skipped). Usage: tests/headless/xpx.sh [:DISPLAY]
D=${1:-:79}
R=$(cd "$(dirname "$0")/../.." && pwd)
IM=convert; command -v magick >/dev/null 2>&1 && IM=magick
for t in Xvfb xdotool import $IM; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
styles=$("$R/build/bin/lhde-theme" find styles 2>/dev/null)
T=$(mktemp -d)
if [ -n "$XPX_KEEP" ]; then trap 'echo "kept $T"' EXIT; else trap 'rm -rf "$T"' EXIT; fi
mkdir -p $T/home/.config/lhde $T/home/.local/state/lhde $T/home/docs/sub
for i in 1 2 3; do echo "file $i" > $T/home/docs/file$i.txt; done
$IM -size 640x480 gradient:blue-yellow $T/home/docs/pic.png 2>/dev/null
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D FLXP_WM_LOG=1 FLXP_TRACE_LOOK=1 FLXP_TRACE_DETAILS=1
[ -n "$styles" ] && export LHDE_WINDOWS=${styles%/index/styles}
unset LHDE_DATA LHDE_SETTINGS FLXP_LHWM FLXP_LOOK FLXP_FOLDERS FLXP_TASKPANE
printf '[theme]\nname = luna\n' > $T/home/.config/lhde/settings.ini
luna=0; [ -n "$styles" ] && [ -f "$styles/luna.msstyles" ] && luna=1
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1024x768x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
fails=0
ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); }
has() { grep -q "$1" $OUT; }
look() { grep '^look: ' $OUT | tail -n 1; }
details() { grep '^details: ' $OUT | tail -n 1; }
# a field of the last look line: the rectangle after WORD as "X Y W H"
rect() { look | sed -n "s/.* $1 \([0-9-]*\),\([0-9-]*\) \([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/p"; }
# the pixel at X Y of the window's client area as "R G B"
pixel() {   # (from the root window: the window's own contents read back black here)
    set -- $1 $2 $(xdotool getwindowgeometry $W 2>/dev/null | sed -n 's/^ *Position: \([0-9]*\),\([0-9]*\).*/\1 \2/p')
    import -window root $T/w.png 2>/dev/null
    $IM $T/w.png -crop 1x1+$(($1 + ${3:-0}))+$(($2 + ${4:-0})) -depth 8 txt:- 2>/dev/null | sed -n 's/^0,0: (\([0-9]*\),\([0-9]*\),\([0-9]*\).*/\1 \2 \3/p'
}
near() {   # "R G B" "R G B" TOLERANCE
    set -- $1 $2 $3
    awk -v a="$1 $2 $3" -v b="$4 $5 $6" -v t="$7" 'BEGIN { split(a, x); split(b, y); for (i = 1; i <= 3; i++) { d = x[i] - y[i]; if (d < 0) d = -d; if (d > t) exit 1 } }'
}
start() {   # NAME flxp.ini lines...
    OUT=$T/$1.out; shift
    printf '[flxp]\n' > $T/home/.config/lhde/flxp.ini
    for l in "$@"; do echo "$l" >> $T/home/.config/lhde/flxp.ini; done
        "$R/build/bin/flxp" --geometry 800x560+0+0 --select $T/home/docs/pic.png $T/home/docs > $OUT 2>&1 & P=$!
    W=$(wait_window 30 --name '^docs$')
    [ -n "$W" ] || { bad "no flxp window ($(tail -n 3 $OUT | tr '\n' '|'))"; return 1; }
}
stop() { kill $P 2>/dev/null; wait $P 2>/dev/null; }

if start xpx "look = xpx"; then
    wait_for 20 has '^flxp: window manager' && wait_for 10 has '^look: xpx .* places 0,'
    case "$(grep '^flxp: window manager' $OUT | tail -n 1)" in *"chrome xpx, header 0 rows") ok "look = xpx: the XP chrome, the XP-extended look" ;;
        *) bad "look = xpx: $(grep '^flxp: window manager' $OUT | tail -n 1)" ;; esac
    wait_for 10 has '^details: .*| pic.png |'
    set -- $(look | sed -n 's/.* client \([0-9]*\)x\([0-9]*\) .*/\1 \2/p'); cw=$1 ch=$2
    set -- $(rect places); px=$1 py=$2 pw=$3 ph=$4
    set -- $(rect band); bx=$1 by=$2 bw=$3 bh=$4
    [ "$px" = 0 ] && [ -n "$pw" ] && [ "$pw" -gt 100 ] && ok "the places pane at the left ($(rect places))" || bad "the places pane: [$(rect places)] ($(look))"
    [ -n "$bh" ] && [ "$bx" = 0 ] && [ "$bw" = "$cw" ] && [ $((by + bh)) = "$ch" ] && ok "the details pane across the bottom ($(rect band), $bh rows)" ||
        bad "the details pane: [$(rect band)] in a ${cw}x$ch client ($(look))"
    [ "$bh" = 68 ] && ok "small by default: 68 rows (5048's 66 under the 2-row edge)" || bad "the pane's height $bh, not 68"
    case "$(look)" in *" status 0 "*) ok "no status bar" ;; *) bad "the status bar shows ($(look))" ;; esac
    d=$(grep '^details: .*| pic.png |' $OUT | tail -n 1)   # (the selection's line: a refill may describe the folder for a moment)
    case "$d" in *"| pic.png |"*) ok "the pane names the selected item ($(echo "$d" | cut -c 1-120))" ;; *) bad "the pane does not name pic.png: $d" ;; esac
    case "$d" in *"| Size | : | "*" KB |"*|*"| Size | : | "*" bytes |"*) ok "and its size ($(echo "$d" | sed 's/.*| Size | : | \([^|]*\)|.*/\1/'))" ;;
        *) bad "no size in the pane: $d" ;; esac
    if [ $luna = 1 ]; then
        # the places pane in Luna's section colour (214,223,247), the band's middle mix(title, pane1) = (78,127,214)
        c=$(pixel $((pw / 2)) $((py + ph - 8)))
        near "$c" "214 223 247" 3 && ok "the places pane in Luna's section colour ($c)" || bad "the places pane's colour $c, not 214 223 247"
        c=$(pixel $((bw / 2)) $((by + bh - 3)))
        near "$c" "78 127 214" 6 && ok "the band's middle in the colour made from Luna's ($c)" || bad "the band's middle $c, not about 78 127 214"
        c=$(pixel 2 $((by + bh - 3)))
        near "$c" "26 74 158" 8 && ok "its ends darker ($c)" || bad "the band's end $c, not about 26 74 158"
    else
        echo "skip the colours: luna not imported"
    fi
    # Win+X: expanded
    xdotool windowfocus $W 2>/dev/null; sleep .3
    xdotool key super+x
    if wait_for 5 sh -c "grep '^details: ' $OUT | tail -n 1 | grep -q '^details: xpx 126 expanded'"; then
        sleep .3
        ok "Win+X: the pane expanded to 126 rows ($(rect band))"
        set -- $(rect band); [ "$4" = 126 ] && ok "and laid out so" || bad "the band is $4 rows after Win+X ($(look))"
    else
        bad "Win+X: $(details | cut -c 1-80)"
    fi
    # the Views drop-down: the slider menu, its Large Icons row
    set -- $(rect views)
    if [ -n "$3" ]; then
        xdotool mousemove --window $W $(($1 + $3 / 2)) $(($2 + $4 / 2)); sleep .2; xdotool click 1
        if wait_for 5 has '^viewslider: at '; then
            l=$(grep '^viewslider: at ' $OUT | tail -n 1)
            set -- $(echo "$l" | sed 's/^viewslider: at \([0-9-]*\),\([0-9-]*\) \([0-9]*\)x\([0-9]*\) row \([0-9]*\) first \([0-9]*\).*/\1 \2 \3 \4 \5 \6/')
            ok "the Views drop-down is the slider menu ($l)"
            xdotool mousemove $(($1 + $3 / 2)) $(($2 + $6 + $5)); sleep .3; xdotool click 1   # row 1: Large Icons
            if wait_for 5 sh -c "grep '^look: ' $OUT | tail -n 1 | grep -q ' view icons@96 '"; then ok "Large Icons: Icons at 96 px"
            else bad "after Large Icons: $(look)"; fi
        else
            bad "no slider menu from the Views button ($(look))"
        fi
    else
        bad "no Views button in the trace ($(look))"
    fi
    if [ -n "$XPX_SHOT" ]; then import -window $W "$XPX_SHOT" 2>/dev/null; fi
    stop
fi

# the XP look as before: the status bar, the task pane's places, XP's Details view (the folder's view remembered above forgotten)
rm -f $T/home/.local/state/lhde/flxp-views*
if start xp; then
    wait_for 20 has '^flxp: window manager' && wait_for 10 has '^look: xp .* list [0-9]'
    case "$(look)" in *" status 1 "*" view details "*) ok "without look: the XP look (status bar, Details: $(look | cut -c 1-60))" ;;
        *) bad "without look: $(look)" ;; esac
    has '^details: ' && bad "a details pane in the XP look ($(details))" || ok "no details pane in the XP look"
    stop
fi
stop_xvfb
echo "$fails failed"
exit $fails
