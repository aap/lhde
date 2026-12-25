#!/bin/sh
# luximport, the Install Windows Files wizard, under Xvfb (no window manager), on the everything pack of the Windows tree make
# check reads ($LHDE_WINDOWS; only read: lhde-pack --everything makes the pack in scratch, or LHDE_TEST_PACK names one): started
# with the pack, Next on the file page inspects it, the contents page's check boxes are cleared but xp's (keyboard: Home, then
# per source Left to fold it, Space to toggle, Down), Next installs with --only xp and goes on to the completing page by
# itself, which lists luna; the scratch Windows tree then holds xp alone and luna's style resolves; Finish ends it, and no
# luximport or lhde-import is left. Then --installed: the page lists xp. LUXIMPORT_TRACE=1 says which page is shown. A home,
# config and data directories of its own. Needs Xvfb, xdotool and python3; skips without a tree holding xp and 4074.
# Usage: tests/headless/luximport.sh [:DISPLAY]
D=${1:-:76}
TOP=$(cd "$(dirname "$0")/../.." && pwd)
B=$TOP/build/bin/luximport
W=${LHDE_WINDOWS:-${XDG_DATA_HOME:-$HOME/.local/share}/lhde-windows}
for t in Xvfb xdotool python3; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
[ -f "$W/xp/source.ini" ] && [ -f "$W/4074/source.ini" ] || { echo "skip: the Windows tree $W has no xp and 4074 sources"; exit 0; }
[ -x "$B" ] || { echo "FAIL: no $B"; exit 1; }
T=$(mktemp -d)
XP=; P=
trap '[ -n "$P" ] && kill $P 2>/dev/null; [ -n "$XP" ] && kill $XP 2>/dev/null; rm -rf "$T"' EXIT
mkdir -p "$T/home" "$T/w"
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_STATE_HOME=$T/home/.state XDG_CACHE_HOME=$T/home/.cache \
       XDG_DATA_HOME=$T/home/.local/share DISPLAY=$D LUXIMPORT_TRACE=1
unset LHDE_DATA
ok=1
fail() { echo "FAIL: $*"; ok=0; }
page() {   # NAME [SECONDS]: wait for the trace line "page NAME"
    n=$(( ${2:-10} * 5 ))
    while [ $n -gt 0 ]; do grep -q "page $1\$" "$T/trace" && return 0; sleep .2; n=$((n - 1)); done
    fail "the $1 page did not come (trace: $(tr '\n' '|' < "$T/trace"))"; return 1
}

PK=${LHDE_TEST_PACK:-}
if [ -z "$PK" ]; then
    "$TOP/tools/lhde-pack" --everything "$W" --out "$T" --name tree --no-annotate > "$T/pack.log" 2>&1 || { echo "FAIL: lhde-pack --everything"; exit 1; }
    PK=$T/tree.zip
fi
# the order of the contents page's sources: the inspection's (the wizard shows lhde-import's own)
LHDE_WINDOWS=$T/w "$TOP/tools/lhde-import" --inspect "$PK" --json > "$T/i.json" || { echo "FAIL: --inspect"; exit 1; }
ids=$(python3 -I -c "import json,sys; print(' '.join(s['id'] for s in json.load(open(sys.argv[1]))['sources']))" "$T/i.json")
echo "sources: $ids"

for i in 1 2 3 4 5 6 7 8 9 10; do [ -e /tmp/.X11-unix/X${D#:} ] || break; sleep .3; done   # the test before on $D gone
Xvfb $D -screen 0 1024x768x24 -nolisten tcp >/dev/null 2>&1 & XP=$!
sleep 1

LHDE_WINDOWS=$T/w "$B" "$PK" 2> "$T/trace" & P=$!
if page file 20; then
    WIN=$(xdotool search --name 'Install Windows Files' | head -n 1)
    xdotool windowfocus --sync "$WIN" 2>/dev/null; sleep .3
    xdotool key Return
    if page contents 120; then
        sleep .5
        xdotool key Home; sleep .2
        for id in $ids; do
            xdotool key Left; sleep .1
            [ "$id" = xp ] || { xdotool key space; sleep .1; }
            xdotool key Down; sleep .1
        done
        sleep .5
        xdotool key Return
        if page progress 10 && page finish 300; then
            for i in $(seq 1 50); do grep -q 'finished,' "$T/trace" && break; sleep .2; done
            grep 'run \|finished' "$T/trace"
            grep -q -- '--only xp --progress' "$T/trace" || fail "lhde-import ran without --only xp"
            grep -q 'finished, [1-9]' "$T/trace" || fail "the completing page lists no theme"
            [ -d "$T/w/xp" ] && [ ! -d "$T/w/4074" ] && echo "the scratch tree: $(ls "$T/w" | tr '\n' ' ')" || fail "the scratch tree holds $(ls "$T/w" | tr '\n' ' ')"
            LHDE_WINDOWS=$T/w "$TOP/build/bin/lhde-theme" explain luna | grep '^visual style' | tee "$T/luna"
            grep -q ' ok ' "$T/luna" || fail "luna's style does not resolve in the scratch tree"
            xdotool key Return   # Finish
        fi
    fi
fi
for i in $(seq 1 25); do kill -0 $P 2>/dev/null || break; sleep .2; done
if kill -0 $P 2>/dev/null; then fail "luximport still running after Finish"; kill $P; fi
wait $P; P=
left=$(pgrep -f "lhde-import .*$T" ; pgrep -f "luximport $PK")
[ -z "$left" ] || fail "left running: $left"

# --installed: what the tree holds now
: > "$T/trace"
LHDE_WINDOWS=$T/w "$B" --installed 2> "$T/trace" & P=$!
page installed 30 && sleep 1
kill $P 2>/dev/null; wait $P 2>/dev/null; P=
[ $ok = 1 ] && echo "luximport: ok"
[ $ok = 1 ]
