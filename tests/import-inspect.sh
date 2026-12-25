#!/bin/sh
# lhde-import --inspect, --only, --progress, --remove, --fetch-free and lhde-pack --everything over the Windows tree make check
# reads ($LHDE_WINDOWS, else ~/.local/share/lhde-windows), which is only read: its everything pack is made into a scratch
# directory (or LHDE_TEST_PACK names one already made), inspected against an empty scratch tree (every source with its
# source.ini's build, every theme complete in the tree complete after the import, the tree itself not touched), against the
# tree itself (everything installed, nothing new), with --only xp (luna under xp, nothing of 4074); a style of the tree
# inspected (its colours and sizes from ut-dump, its frame set's recipe), RealAero (the themes it makes available); the pack imported into a scratch tree with
# --only xp --progress (the @progress lines up to their total, luna's style resolving), --remove xp; --fetch-free from a
# local HTTP server: a 404 (exit 3, "not published yet"), then a pack with the right sha256 imported. Skips without a tree
# holding xp and 4074, or without python3. Config and data homes of its own.
cd "$(dirname "$0")/.." || exit 1
W=${LHDE_WINDOWS:-${XDG_DATA_HOME:-$HOME/.local/share}/lhde-windows}
command -v python3 >/dev/null 2>&1 || { echo "skip: needs python3"; exit 0; }
[ -f "$W/xp/source.ini" ] && [ -f "$W/4074/source.ini" ] || { echo "skip: the Windows tree $W has no xp and 4074 sources"; exit 0; }
T=$(mktemp -d)
SRV=
trap '[ -n "$SRV" ] && kill $SRV 2>/dev/null; rm -rf "$T"' EXIT
export XDG_CONFIG_HOME=$T/config XDG_DATA_HOME=$T/data XDG_CACHE_HOME=$T/cache
unset LHDE_DATA
fails=0
ok() { echo "ok   $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }
check() {   # WHAT PYTHON-EXPRESSION-OVER-d FILE
    if python3 -I -c "import json,sys; d=json.load(open(sys.argv[1])); sys.exit(0 if ($2) else 1)" "$3"; then ok "$1"; else fail "$1"; fi
}
snap() { (cd "$W" && find . -path ./index -prune -o -print | sort; find . -type f -newer "$T/stamp" -print) | cksum; }
touch "$T/stamp"
before=$(snap)

P=${LHDE_TEST_PACK:-}
if [ -z "$P" ]; then
    tools/lhde-pack --everything "$W" --out "$T" --name tree --no-annotate > "$T/pack.log" 2>&1 || { fail "lhde-pack --everything"; tail "$T/pack.log"; }
    P=$T/tree.zip
fi
[ -f "$P" ] && ok "the everything pack ($(du -k "$P" | cut -f1) KB)" || fail "no pack $P"

# against an empty tree: every source, its build; the themes complete in the tree are complete after the import
mkdir -p "$T/empty"
LHDE_WINDOWS="$W" tools/lhde-import --list --json > "$T/tree.json" || fail "--list --json over the tree"
LHDE_WINDOWS="$T/empty" tools/lhde-import --inspect "$P" --json > "$T/i1.json" || fail "--inspect the pack"
builds=$(for s in "$W"/*/source.ini; do printf '%s=%s ' "$(basename "$(dirname "$s")")" "$(sed -n 's/^build *= *//p' "$s")"; done)
check "the pack's kind" "d['kind'] == 'pack'" "$T/i1.json"
check "every source of the tree, with its build ($builds)" \
    "all({s['id']: s['build'] for s in d['sources']}.get(k) == v for k, v in (x.split('=') for x in '$builds'.split()))" "$T/i1.json"
check "nothing installed yet: every source new" "all(not s['installed'] and s['new_files'] == s['files'] for s in d['sources'])" "$T/i1.json"
python3 -I -c "import json,sys; print(' '.join(t['name'] for t in json.load(open(sys.argv[1]))['themes'] if t['state'] == 'complete'))" "$T/tree.json" > "$T/complete"
echo "     complete in the tree: $(cat "$T/complete")"
check "the tree's complete themes complete after the import" \
    "set(open('$T/complete').read().split()) <= {t['name'] for t in d['themes'] if t['state'] == 'complete'}" "$T/i1.json"
check "luna complete and new, listed under xp" \
    "any(t['name'] == 'luna' and t['state'] == 'complete' and t['new'] for t in d['themes']) and any(t['name'] == 'luna' for s in d['sources'] if s['id'] == 'xp' for t in s['themes'])" "$T/i1.json"
check "jade4074 under 4074" "any(t['name'] == 'jade4074' for s in d['sources'] if s['id'] == '4074' for t in s['themes'])" "$T/i1.json"

# --only xp: the 4074 themes stay unavailable
LHDE_WINDOWS="$T/empty" tools/lhde-import --inspect "$P" --json --only xp > "$T/i2.json" || fail "--inspect --only xp"
check "--only xp: xp chosen alone" "[s['id'] for s in d['sources'] if s['chosen']] == ['xp']" "$T/i2.json"
check "--only xp: jade4074 not available" "all(t['state'] == 'unavailable' for t in d['themes'] if t['name'] == 'jade4074')" "$T/i2.json"

# against the tree itself: everything there already
LHDE_WINDOWS="$W" tools/lhde-import --inspect "$P" --json > "$T/i3.json" || fail "--inspect against the tree"
check "against the tree: every source installed, nothing new to copy" \
    "all(s['installed'] and s['new_files'] == 0 for s in d['sources'])" "$T/i3.json"

# a style of the tree: what ut-dump says, and the theme of its name (a bare style) available
S=$(ls "$W"/4074/themes/*/*.msstyles 2>/dev/null | head -n 1)
if [ -n "$S" ]; then
    LHDE_WINDOWS="$T/empty" tools/lhde-import --inspect "$S" --json > "$T/i4.json" || fail "--inspect $S"
    n=$(basename "$S" .msstyles | tr A-Z a-z)
    check "the style $n: PACKTHEM 4, colours and sizes" \
        "d['kind'] == 'style' and d['style']['format'] == 4 and d['style']['colours'] and 'Normal' in d['style']['sizes']" "$T/i4.json"
    check "the style $n: its glass frame set made by the recipe" "d['sources'][0]['recipes'] == ['frames/$n'] if d['style']['composited'] else True" "$T/i4.json"
    LHDE_WINDOWS="$T/empty" tools/lhde-import --inspect "$S" > "$T/i4.txt" && grep -q "colours" "$T/i4.txt" && ok "the style's text report" || fail "the style's text report"
fi
# RealAero dropped in by hand: aero4074 and aerovision under it
R=$W/local/themes/realaero.msstyles
if [ -f "$R" ]; then
    LHDE_WINDOWS="$T/empty" tools/lhde-import --inspect "$R" --json > "$T/i5.json" || fail "--inspect realaero"
    check "realaero: its name, the frame sets realaero and aerovision, aero4074 and aerovision under it" \
        "d['style']['name'] == 'realaero' and d['sources'][0]['recipes'] == ['frames/realaero', 'frames/aerovision'] and {'aero4074', 'aerovision'} <= {t['name'] for t in d['sources'][0]['themes']}" "$T/i5.json"
fi
[ "$(snap)" = "$before" ] && ok "the tree $W untouched by the inspections" || fail "the tree $W changed"

# import with --only xp --progress, then --remove xp
tools/lhde-import --windows "$T/w" --no-annotate --pack "$P" --only xp --progress > "$T/imp.log" 2>&1 || fail "--pack --only xp"
last=$(grep '^@progress [0-9]* [1-9]' "$T/imp.log" | tail -n 1)
echo "     $last"
echo "$last" | awk '{ exit !($2 == $3 && $3 > 0) }' && ok "@progress up to its total" || fail "@progress: the last line is [$last]"
[ -d "$T/w/xp" ] && [ ! -d "$T/w/4074" ] && ok "--only xp: xp alone imported" || fail "--only xp imported $(ls "$T/w")"
LHDE_WINDOWS="$T/w" build/bin/lhde-theme explain luna | grep -q '^visual style .* ok ' && ok "luna's style resolves in the scratch tree" || fail "luna's style in the scratch tree"
tools/lhde-import --windows "$T/w" --remove xp > "$T/rm.log" 2>&1 || fail "--remove xp"
[ ! -d "$T/w/xp" ] && ! [ -e "$T/w/index/styles/luna.msstyles" ] && ok "--remove xp: gone, and from the index" || fail "--remove xp left $(ls "$T/w")"
tools/lhde-import --windows "$T/w" --remove nosuch > /dev/null 2>&1 && fail "--remove of a source that is not there succeeded" || ok "--remove nosuch refused"

# --fetch-free from a local server: a 404, then a pack with its sha256
port=$(python3 -I -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
mkdir -p "$T/www" "$T/src"
(cd "$T/www" && exec python3 -I -m http.server --bind 127.0.0.1 "$port") > "$T/srv.log" 2>&1 & SRV=$!
tools/lhde-pack --profile museum --from-tree "$W" --sources xp --no-local --no-tar --zip --no-annotate --out "$T/www" --name small > "$T/small.log" 2>&1 || fail "the small pack"
for i in 1 2 3 4 5 6 7 8 9 10; do python3 -I -c "import urllib.request; urllib.request.urlopen('http://127.0.0.1:$port/')" 2>/dev/null && break; sleep .3; done
printf 'version = 0\nname = missing\nurl = http://127.0.0.1:%s/$(name).zip\nsha256 = 00\n' "$port" > "$T/src/free-pack.conf"
LHDE_SOURCES=$T/src tools/lhde-import --windows "$T/f" --fetch-free > "$T/f1.log" 2>&1; rc=$?
[ $rc = 3 ] && grep -q 'not published yet' "$T/f1.log" && ok "--fetch-free: a 404 says the pack is not published yet" || { fail "--fetch-free 404: exit $rc"; cat "$T/f1.log"; }
sum=$(python3 -I -c "import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())" "$T/www/small.zip")
printf 'version = 0\nname = small\nurl = http://127.0.0.1:%s/$(name).zip\nsha256 = %s\n' "$port" "$sum" > "$T/src/free-pack.conf"
LHDE_SOURCES=$T/src tools/lhde-import --windows "$T/f" --no-annotate --fetch-free > "$T/f2.log" 2>&1 && [ -d "$T/f/xp" ] && [ -f "$T/cache/lhde/small.zip" ] \
    && ok "--fetch-free: downloaded, checked, imported" || { fail "--fetch-free of the small pack"; tail -n 5 "$T/f2.log"; }
kill $SRV 2>/dev/null; wait $SRV 2>/dev/null; SRV=
echo "$fails failed"
exit $fails
