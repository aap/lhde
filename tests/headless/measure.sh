#!/bin/sh
# tools/lhde-measure on a small session (Xvfb, luxwm, picom with the session's picom-glass.conf on xrender when installed):
# two seconds measured, the table has a row for luxwm, picom and the X server and a session total, and the repaints line;
# its JSON holds the same rows. aurorademo's options: a wrong one is a usage error (exit 2), the new ones parse; when the
# build has the preview-pane scene (examples/examples.mk: imported by lhde-import) its --stats line appears every second
# (vectors and --sprites), -b times the sprite path, and lhde-measure --workload aurora shows the demo's row and its fps.
# Needs Xvfb and python3. Usage: tests/headless/measure.sh [:DISPLAY]
D=${1:-:79}
R=$(cd "$(dirname "$0")/../.." && pwd)
M=$R/tools/lhde-measure
A=$R/build/examples/aurorademo
for t in Xvfb python3 xdotool; do command -v $t >/dev/null 2>&1 || { echo "skip: needs $t"; exit 0; }; done
[ -x "$R/build/bin/luxwm" ] && [ -x "$A" ] || { echo "FAIL build/bin/luxwm or build/examples/aurorademo not built (make)"; exit 1; }
T=$(mktemp -d)
mkdir -p $T/home/.config/lhde
printf '[theme]\nname = classic\n' > $T/home/.config/lhde/settings.ini
export HOME=$T/home XDG_CONFIG_HOME=$T/home/.config XDG_DATA_HOME=$T/home/.local/share XDG_STATE_HOME=$T/home/.local/state \
       XDG_CACHE_HOME=$T/home/.cache DISPLAY=$D LHDE_WINDOWS=/nonexistent
unset LHDE_DATA LHDE_SETTINGS
. "$(dirname "$0")/wait.sh"
start_xvfb $D -screen 0 1024x768x24 -nolisten tcp || { echo "FAIL Xvfb $D did not start"; stop_xvfb; rm -rf $T; exit 1; }
fails=0
ok() { echo "ok   $*"; }
fail() { echo "FAIL $*"; fails=$((fails + 1)); }
"$R/build/bin/luxwm" > $T/luxwm.log 2>&1 & PW=$!
wm_up() { xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; }
wait_for 20 wm_up || echo "note: luxwm did not announce itself"
PP=
if command -v picom >/dev/null 2>&1; then
    picom --config "$R/session/picom-glass.conf" --backend xrender --blur-method gaussian --blur-size 5 --blur-deviation 1.2 \
        > $T/picom.log 2>&1 & PP=$!
    sleep 1
    kill -0 $PP 2>/dev/null && echo "note: picom runs" || { PP=; echo "note: picom did not start"; }
else
    echo "note: no picom"
fi

python3 -I "$M" --seconds 2 --json $T/m.json > $T/out.txt 2> $T/err.txt; rc=$?
sed 's/^/  | /' $T/out.txt
[ $rc = 0 ] && ok "lhde-measure --seconds 2 exits 0" || { fail "lhde-measure exits $rc"; sed 's/^/  ! /' $T/err.txt; }
grep -q '^process  *CPU %  *RSS MB  *wakeups/s  *GPU %$' $T/out.txt && ok "the table's header" || fail "no table header"
grep -q '^luxwm  ' $T/out.txt && ok "a row for luxwm" || fail "no row for luxwm"
grep -q '^X server (Xvfb)  ' $T/out.txt && ok "a row for the X server" || fail "no row for the X server"
grep -q '^session total  ' $T/out.txt && ok "the session's total" || fail "no session total"
if [ -n "$PP" ]; then
    grep -q '^picom  ' $T/out.txt && ok "a row for picom" || fail "no row for picom"
    grep -q '^repaints per second: [0-9.]*, full-screen: [0-9.]* (XDamage on the compositor' $T/out.txt \
        && ok "the repaints line (XDamage on picom's overlay)" || fail "no repaints line from the overlay's damage"
fi
python3 -I -c 'import json, sys; r = json.load(open(sys.argv[1])); n = [x["process"] for x in r["rows"]]; sys.exit(not ("luxwm" in n and any(p.startswith("X server") for p in n)))' \
    $T/m.json && ok "the JSON has the rows" || fail "the JSON lacks the rows"

# aurorademo's options
"$A" --frobnicate > /dev/null 2> $T/a.err; rc=$?
[ $rc = 2 ] && grep -q '^usage: aurorademo' $T/a.err && ok "aurorademo: a wrong option is a usage error" || fail "aurorademo --frobnicate exits $rc"
"$A" pane --size 0x9 > /dev/null 2> $T/a.err; rc=$?
[ $rc = 2 ] && ok "aurorademo: --size 0x9 refused" || fail "aurorademo --size 0x9 exits $rc"
"$A" pane --size 200x40 --fps 10 --threads 1 --sprites --stats -b 3 > $T/a.out 2> $T/a.err; rc=$?
if [ $rc = 1 ] && grep -q 'no preview-pane aurora' $T/a.err; then
    ok "aurorademo: the new options parse (this build has no pane scene: the rest skipped)"
    echo "skip: the demo's --stats and the workload need the imported preview-pane scene"
else
    [ $rc = 0 ] && grep -q '^pane 200x40, sprites: [0-9.]* ms/frame' $T/a.out && ok "aurorademo -b with --sprites: $(tail -1 $T/a.out)" \
        || fail "aurorademo -b --sprites exits $rc: $(cat $T/a.out $T/a.err)"
    for how in "" --sprites; do
        "$A" pane --size 200x40 --fps 20 --threads 1 $how --stats > /dev/null 2> $T/s.err & PA=$!
        wait_for 10 grep -q 'fps' $T/s.err; kill $PA 2>/dev/null; wait $PA 2>/dev/null
        grep -q '^aurorademo: [0-9.]* fps, [0-9.]* ms a frame (max [0-9.]* ms), CPU [0-9.]* ms a frame' $T/s.err \
            && ok "aurorademo ${how:-(vectors)} --stats: $(head -1 $T/s.err)" || fail "aurorademo $how --stats printed: $(cat $T/s.err)"
    done
    python3 -I "$M" --seconds 2 --warmup 1.5 --workload aurora 200x40 --fps 20 --sprites > $T/w.txt 2>&1; rc=$?
    sed 's/^/  | /' $T/w.txt
    [ $rc = 0 ] && grep -q '^aurorademo  ' $T/w.txt && grep -q '^aurorademo: [0-9.]* fps' $T/w.txt \
        && ok "lhde-measure --workload aurora: the demo's row and its fps" || fail "lhde-measure --workload aurora (exit $rc)"
fi
pgrep -f "$A" > /dev/null && fail "an aurorademo is left running" || ok "no aurorademo left"

[ -n "$PP" ] && kill $PP 2>/dev/null
kill $PW 2>/dev/null; wait $PW $PP 2>/dev/null
stop_xvfb
rm -rf $T
[ $fails = 0 ] && echo "all passed" || echo "$fails failed"
exit $fails
