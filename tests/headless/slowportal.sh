#!/bin/sh
# flxp starts at once when a server does not answer (docs/USAGE.md "How the Explorer lists a folder"): a bookmark and a
# folder remembered in flxp-views lie on a mount whose server hangs (tests/headless/slowfs.c's LHDE_SLOW_HANG_PREFIX, every
# call there blocking SLOWPORTAL_HANG_MS, 8 s; LHDE_SLOW_REMOTE=1), the shim's LHDE_SLOW_MAIN_LOG writing every call from
# the main thread. Each run asserts the window's first list within 2 s and, at the end, that the main thread made no call
# under the hung mount:
#   - the portal: flxp without a folder from a local directory, the XP frame and the Longhorn one (FLXP_LHWM) on My Computer
#   - flxp started in the hung folder (the current directory): the window and its title at once, the File menu opens, a
#     bookmark (the Bookmarks menu) goes to a local folder
#   - a local folder, the hung bookmark opened from the Bookmarks menu: the title at once, the window goes on to another
#     bookmark
# FLXP_TRACE_STALLS=600: no message takes 600 ms or more (a path that does not answer costs the window a quarter of a second).
# A HOME and XDG directories of its own. Needs Xvfb and xdotool.
# Usage: tests/headless/slowportal.sh [:DISPLAY]   (SLOWPORTAL_KEEP=1 keeps the scratch directory and says where)
D=${1:-:74}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/flxp
SHIM=$TOP/build/tests/slowfs.so
HANG_MS=${SLOWPORTAL_HANG_MS:-8000}
for t in Xvfb xdotool; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
[ -f "$SHIM" ] || { echo "FAIL no $SHIM (make tests)"; exit 1; }
T=$(mktemp -d)
if [ -n "$SLOWPORTAL_KEEP" ]; then trap 'echo "kept $T"' EXIT; else trap 'rm -rf "$T"' EXIT; fi
HUNG=$T/net/stuck
mkdir -p $T/home/.config/lhde $T/home/.config/gtk-3.0 $T/home/.local/state/lhde $HUNG/sub $T/local/one $T/net/ok
: > $T/local/a.txt
printf 'file://%s stuckmark\nfile://%s\n' "$HUNG/sub" "$T/local" > $T/home/.config/gtk-3.0/bookmarks
printf '%s\tdetails\n' "$HUNG/sub" > $T/home/.local/state/lhde/flxp-views
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D FLXP_TRACE_LIST=1 FLXP_TRACE_STALLS=600 TMPDIR=$T
unset LHDE_DATA LHDE_SETTINGS FLXP_LHWM FLXP_FOLDERS
printf '[flxp]\nthumbnails = 0\n' > $T/home/.config/lhde/flxp.ini
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1280x1024x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; exit 1; }
fails=0
ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); }
now() { echo $(( $(date +%s%N) / 1000000 )); }
listed() { grep -q '^list: ' $T/out; }
title_is() { [ "$(xdotool getwindowname $W 2>/dev/null)" = "$1" ]; }
nwin() { xdotool search --onlyvisible --name '.*' 2>/dev/null | wc -l; }
# the Bookmarks menu's entry N from the end (1: the last, "local"; 2: "stuckmark")
bookmark() {
    xdotool key alt+b; sleep .4
    _i=0; while [ $_i -lt $1 ]; do xdotool key Up; sleep .1; _i=$((_i + 1)); done
    xdotool key Return
}

start() {   # NAME DIR ARGS...: flxp started in DIR with ARGS under the shim
    name=$1; dir=$2; shift 2
    rm -f $T/main.log $T/out
    T0=$(now)
    (cd "$dir" && exec env LD_PRELOAD=$SHIM LHDE_SLOW_PREFIX=$T/net LHDE_SLOW_MS=50 LHDE_SLOW_REMOTE=1 \
        LHDE_SLOW_HANG_PREFIX=$HUNG LHDE_SLOW_HANG_MS=$HANG_MS LHDE_SLOW_MAIN_LOG=$T/main.log \
        "$B" "$@") > $T/out 2>&1 & P=$!
    W=$(wait_window 10 --class Flxp)
    if [ -z "$W" ]; then bad "$name: no window within 10 s"; return 1; fi
    xdotool windowfocus $W 2>/dev/null
    return 0
}

finish() {   # NAME: flxp ended; the main thread's calls under the hung mount, the stalls
    kill $P 2>/dev/null; wait $P 2>/dev/null
    touch $T/main.log
    n=$(grep -c "^MAIN .* $HUNG" $T/main.log)
    if [ "$n" = 0 ]; then ok "$1: no call under the hung mount from the main thread"
    else bad "$1: $n calls under the hung mount from the main thread: $(grep "^MAIN .* $HUNG" $T/main.log | head -n 3 | tr '\n' '|')"
        awk '/^MAIN /{n=0; print "     " $0; next} /^  #/{ if (n++ < 8) print "     " $0 }' $T/main.log | head -n 40
    fi
    s=$(grep '^stall: ' $T/out | grep -v ' message 0x0106')
    if [ -z "$s" ]; then ok "$1: no message took 600 ms or more"
    else bad "$1: messages of 600 ms or more: $(echo "$s" | head -n 5 | tr '\n' '|')"; fi
}

# the portal, XP frame: flxp with no folder from a local directory
if start portal-xp $T/local --geometry 900x600+0+0; then
    if wait_for 2 listed; then ok "portal-xp: the window listed $(( $(now) - T0 )) ms after the start"
    else bad "portal-xp: no list within 2 s ($(tail -n 3 $T/out | tr '\n' '|'))"; fi
    finish portal-xp
fi

# the portal, Longhorn frame, on My Computer
FLXP_LHWM=1; export FLXP_LHWM
if start portal-longhorn $T/local --geometry 900x600+0+0 ::computer; then
    if wait_for 2 listed; then ok "portal-longhorn: My Computer listed $(( $(now) - T0 )) ms after the start"
    else bad "portal-longhorn: no list within 2 s ($(tail -n 3 $T/out | tr '\n' '|'))"; fi
    finish portal-longhorn
fi
unset FLXP_LHWM

# started in the hung folder
if start hung-cwd $HUNG/sub --geometry 900x600+0+0; then
    if wait_for 2 title_is sub; then ok "hung-cwd: the window on \"sub\" $(( $(now) - T0 )) ms after the start"
    else bad "hung-cwd: the title is \"$(xdotool getwindowname $W 2>/dev/null)\" 2 s after the start"; fi
    w0=$(nwin); more() { [ "$(nwin)" -gt "$w0" ]; }
    xdotool key alt+f
    if wait_for 3 more; then ok "hung-cwd: the File menu opens"; else bad "hung-cwd: no File menu within 3 s"; fi
    xdotool key Escape; sleep .2; xdotool key Escape; sleep .3
    bookmark 1
    if wait_for 3 title_is local && wait_for 3 listed; then ok "hung-cwd: the bookmark \"local\" opened"
    else bad "hung-cwd: after the bookmark \"local\" the title is \"$(xdotool getwindowname $W 2>/dev/null)\""; fi
    finish hung-cwd
fi

# a local folder, the hung bookmark opened
if start hung-bookmark $T/local --geometry 900x600+0+0 $T/local; then
    wait_for 2 listed || bad "hung-bookmark: \"local\" not listed within 2 s"
    t0=$(now); bookmark 2
    if wait_for 2 title_is sub; then ok "hung-bookmark: \"stuckmark\" opened, its title $(( $(now) - t0 )) ms after Return"
    else bad "hung-bookmark: the title is \"$(xdotool getwindowname $W 2>/dev/null)\" 2 s after Return"; fi
    sleep .5
    bookmark 1
    if wait_for 3 title_is local; then ok "hung-bookmark: the window goes on to \"local\""
    else bad "hung-bookmark: the title is \"$(xdotool getwindowname $W 2>/dev/null)\" after the bookmark \"local\""; fi
    finish hung-bookmark
fi

# the Open dialog (flxp-portal's), XP look: its places bar holds the bookmarks
B=$TOP/build/bin/flxp-filedialog
if start filedialog $T/local --look xp --open --directory-start $T/local; then
    if wait_for 2 listed; then ok "filedialog: the Open dialog listed $(( $(now) - T0 )) ms after the start"
    else bad "filedialog: no list within 2 s ($(tail -n 3 $T/out | tr '\n' '|'))"; fi
    finish filedialog
fi

stop_xvfb
[ $fails = 0 ] && echo PASS || { echo FAIL; exit 1; }
