#!/bin/sh
# New since the last visit, after ROX-Filer (docs/USAGE.md "New files in bold"): a file added after a folder was shown and
# left comes back bold on the next visit, and ordinary after the visit after that; leaving (going up) and closing the
# window write the folder's seen time to flxp-views; new_files = 0 in flxp.ini turns it off. FLXP_TRACE_NEW says which
# entries a listing drew bold; the Details view is read back once to see the name in bold (more ink than a name as long
# not bold). A HOME and XDG directories of its own. Needs Xvfb and xdotool (python3's PIL and ImageMagick's import for the
# ink, else that check skips).
# Usage: tests/headless/newfiles.sh [:DISPLAY]
D=${1:-:76}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/flxp
for t in Xvfb xdotool; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
T=$(mktemp -d)
if [ -n "$NEWFILES_KEEP" ]; then trap 'echo "kept $T"' EXIT; else trap 'rm -rf "$T"' EXIT; fi
mkdir -p $T/home/.config/lhde $T/top/dir
echo old > $T/top/dir/stale.txt
touch -t 202001010000 $T/top/dir/stale.txt
VIEWS=$T/home/.local/state/lhde/flxp-views
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D FLXP_TRACE_NEW=1 TMPDIR=$T
unset LHDE_DATA LHDE_SETTINGS FLXP_LHWM FLXP_FOLDERS
printf '[flxp]\nthumbnails = 0\ndefault_view = details\nplaces_bar = 0\nplaces_pane = 0\n' > $T/home/.config/lhde/flxp.ini
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1280x1024x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
fails=0
ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); }
lines() { grep -c "^new: $T/top/dir:" $T/out; }
more() { [ "$(lines)" -gt "$n0" ]; }
last() { grep "^new: $T/top/dir:" $T/out | tail -n 1 | sed "s|^new: $T/top/dir: *||"; }
seen() { sed -n "s|^$T/top/dir\t.*seen=\([0-9]*\).*|\1|p" $VIEWS 2>/dev/null; }
title_is() { [ "$(xdotool getwindowname $W 2>/dev/null)" = "$1" ]; }
up() { xdotool key BackSpace; wait_for 3 title_is top; }
into() { n0=$(lines); xdotool key Home; sleep .3; xdotool type --delay 80 dir; sleep .5; xdotool key Return; wait_for 3 more; }

(cd $T && exec "$B" --geometry 700x400+0+0 $T/top/dir) > $T/out 2>&1 & P=$!
W=$(wait_window 10 --class Flxp)
xdotool windowfocus $W 2>/dev/null
n0=0
if wait_for 3 more && [ -z "$(last)" ]; then ok "first visit: nothing new"; else bad "first visit: new: [$(last)]"; fi
up || bad "Backspace did not go up to top"
s1=$(seen)
if [ -n "$s1" ]; then ok "leaving wrote seen=$s1"; else bad "no seen time for the folder in flxp-views: $(cat $VIEWS 2>/dev/null | tr '\t\n' ' |')"; fi
sleep 1.2
echo new > $T/top/dir/fresh.txt
into
if [ "$(last)" = "fresh.txt" ]; then ok "next visit: fresh.txt new"; else bad "next visit: new: [$(last)]"; fi
# the Details view's name in bold: more ink in fresh.txt's name than in stale.txt's (as long), the window's last two rows
# of text in the Name column above the status bar (the list at the left: no places pane; the status bar's "2 objects" is at
# the window's bottom, 400 rows, and as dark as a name where DejaVu Sans stands in for Tahoma)
if python3 -c 'import PIL' 2>/dev/null && command -v import >/dev/null 2>&1; then
    sleep .5
    import -window root $T/shot.png 2>/dev/null
    r=$(python3 - $T/shot.png <<'EOF'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('L')
x0, x1 = 16, 120
dark = [sum(1 for x in range(x0, x1) if im.getpixel((x, y)) < 110) for y in range(0, 340)]
bands, cur = [], None
for y, d in enumerate(dark):
    if d and cur is None: cur = [y, 0]
    if d: cur[1] += d
    if not d and cur is not None: bands.append(cur); cur = None
if len(bands) < 2: print('none'); sys.exit()
print('%d %d' % (bands[-2][1], bands[-1][1]))
EOF
)
    set -- $r
    if [ "$1" = none ] || [ -z "$2" ]; then bad "no rows of text found in $T/shot.png"
    elif [ $(( $1 * 100 )) -gt $(( $2 * 115 )) ]; then ok "fresh.txt's name is bold (ink $1 against stale.txt's $2)"
    else bad "fresh.txt's name not bold: ink $1 against stale.txt's $2"; fi
else echo "skip: the ink of the bold name (needs python3's PIL and ImageMagick's import)"; fi
up
sleep 1.2
into
if [ -z "$(last)" ]; then ok "the visit after: nothing new"; else bad "the visit after: new: [$(last)]"; fi
# closing the window writes the seen time too
s2=$(seen)
sleep 1.2
xdotool key alt+f; sleep .4; xdotool key c
wait_for 5 sh -c "! kill -0 $P 2>/dev/null"
s3=$(seen)
if [ -n "$s3" ] && [ "$s3" -gt "$s2" ]; then ok "closing wrote seen=$s3"; else bad "closing: seen $s2 -> $s3"; fi
kill $P 2>/dev/null; wait $P 2>/dev/null

# new_files = 0: nothing bold, nothing written
printf 'new_files = 0\n' >> $T/home/.config/lhde/flxp.ini
sleep 1.2
echo newer > $T/top/dir/newer.txt
(cd $T && exec "$B" --geometry 700x400+0+0 $T/top/dir) > $T/out 2>&1 & P=$!
W=$(wait_window 10 --class Flxp)
n0=0
if wait_for 3 more && [ -z "$(last)" ]; then ok "new_files = 0: nothing new"; else bad "new_files = 0: new: [$(last)]"; fi
kill $P 2>/dev/null; wait $P 2>/dev/null

stop_xvfb
[ $fails = 0 ] && echo PASS || { echo FAIL; exit 1; }
