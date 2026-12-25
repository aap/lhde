"""lhde-import's look before the leap, and the tree's own account (docs/USAGE.md "Installing Windows files"):

  inspect(FILE)   what FILE (an ISO, a WIM, a Windows directory, a resource pack, a visual style, a zip or directory of
                  downloaded styles) holds and what importing it would make of the Windows tree: per source its build, its
                  files with their sizes (new, or already in the tree and kept), the recipes it feeds, and the themes it makes
                  available or complete. Nothing is written to the Windows tree: the tree as it would be after the import is
                  an overlay in a scratch directory (symbolic links to the tree's files and to the candidate's, the recipes'
                  outputs as markers: a manifest naming the recipe), and liblhde's resolver judges each theme there
                  (`lhde-theme explain THEME`: a theme is complete when no component of it is missing).
  listing()       the tree's sources, its styles dropped in by hand, and the themes' state (lhde-import --list --json)
  remove(ID)      a source (or style:NAME, a style of local/themes) out of the tree, with what the recipes made of it
  fetch_free()    the published free pack (share/sources/free-pack.conf: its URL and sha256) downloaded, checked, imported

The JSON of inspect and listing is what luximport (the Install Windows Files wizard) shows; the text is for the terminal.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

import lhdeimport as L
import lhdetree as T


# ---------------------------------------------------------------- what kind of file
def kind_of(path):
    """pack | iso | wim | dir | style | styles, from the name and, for a directory or zip, from what it holds"""
    lo = path.lower()
    if os.path.isdir(path):
        if os.path.isfile(os.path.join(path, 'MANIFEST')) or any(
                os.path.isfile(os.path.join(path, d, 'source.ini')) for d in os.listdir(path)):
            return 'pack'
        subs = [x for x in os.listdir(path) if os.path.isdir(os.path.join(path, x))]
        if len(subs) == 1 and os.path.isfile(os.path.join(path, subs[0], 'MANIFEST')):
            return 'pack'
        for w in ('', 'windows', 'winnt', 'reactos', 'i386', 'amd64'):
            d = T.ci_path(path, w) if w else path
            if os.path.isdir(d) and any(x.lower() in ('explorer.exe', 'explorer.ex_') for x in os.listdir(d)):
                return 'dir'
        return 'styles'
    if lo.endswith('.msstyles'):
        return 'style'
    if lo.endswith('.iso'):
        return 'iso'
    if lo.endswith('.wim'):
        return 'wim'
    if '.tar' in lo:
        return 'pack'
    if lo.endswith('.zip'):
        import zipfile
        try:
            names = zipfile.ZipFile(path).namelist()
        except Exception:
            return 'styles'
        if any(n.split('/')[-1] == 'MANIFEST' and n.count('/') <= 1 for n in names) or \
                any(re.match(r'^([^/]+/)?[^/]+/source\.ini$', n) for n in names):
            return 'pack'
        return 'styles'
    if lo.endswith(('.rar', '.7z', '.exe', '.cab')):
        return 'styles'
    return 'pack'


# ---------------------------------------------------------------- the overlay: the tree as it would be
def _link(src, dst, origin, owners):
    """dst (in the overlay) made to show src: a symbolic link when nothing is there; a directory already linked from elsewhere
    becomes a real directory of links to both; a file already there stays (lhde-import keeps a file the tree has)"""
    if not os.path.lexists(dst):
        os.symlink(os.path.realpath(src), dst)
        owners.append((os.path.realpath(src), origin))
        return
    if not os.path.isdir(src) or not os.path.isdir(dst):
        return
    if os.path.islink(dst):
        old = os.path.realpath(dst)
        os.unlink(dst)
        os.makedirs(dst)
        for x in os.listdir(old):
            os.symlink(os.path.join(old, x), os.path.join(dst, x))
    for x in os.listdir(src):
        _link(os.path.join(src, x), os.path.join(dst, x), origin, owners)


def _real_dir(S, rel):
    """S/rel as a real directory (its levels too): written to by the overlay's reindex and markers, never through a link"""
    p = S
    for c in rel.split('/'):
        p = os.path.join(p, c)
        if os.path.islink(p):
            old = os.path.realpath(p)
            os.unlink(p)
            os.makedirs(p)
            for x in os.listdir(old):
                os.symlink(os.path.join(old, x), os.path.join(p, x))
        else:
            os.makedirs(p, exist_ok=True)
    return p


class Overlay:
    """a scratch Windows tree: the real tree W's sources, local/ and generated/ linked in, then the candidate's parts"""
    def __init__(self, W, S):
        self.W, self.S, self.owners, self.markers = W, S, [], []
        os.makedirs(S)
        if os.path.isdir(W):
            for x in sorted(os.listdir(W)):
                if x in ('index',) or x.startswith('.') or not os.path.isdir(os.path.join(W, x)):
                    continue
                _link(os.path.join(W, x), os.path.join(S, x), ('have', x if x not in T.SPECIAL else None), self.owners)
        for d in ('local/themes', 'generated/frames', 'generated/packs', 'generated/schemes', 'generated/aurora'):
            _real_dir(S, d)

    def add(self, src, rel, sid):
        """the candidate's src as S/rel (a source's directory, local/..., a style file)"""
        dst = os.path.join(self.S, rel)
        _real_dir(self.S, os.path.dirname(rel)) if os.path.dirname(rel) else None
        _link(src, dst, ('new', sid), self.owners)

    def marker(self, kind, target, spec, sid):
        """a recipe's output as it would be: generated/frames/T/manifest.ini, generated/packs/B/manifest-T.ini,
        generated/aurora/manifest-T.ini (the resolver counts a frame set or a pack's pixels as there by its manifest)"""
        G = os.path.join(self.S, 'generated')
        if kind == 'frames':
            d, m = os.path.join(G, 'frames', target), 'manifest.ini'
        elif kind == 'packs':
            d, m = os.path.join(G, 'packs', target.split('/')[0]), 'manifest-%s.ini' % target.replace('/', '-')
        else:
            d, m = os.path.join(G, 'aurora'), 'manifest-%s.ini' % target
        if os.path.lexists(os.path.join(d, m)) or (kind == 'frames' and os.path.lexists(d)):
            return False   # the tree has it already
        if os.path.islink(d):
            _real_dir(self.S, os.path.relpath(d, self.S))
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, m), 'w') as f:
            f.write('; lhde-import --inspect: what the recipe would make\n[recipe]\nkind = %s\nargs = %s\n'
                    % (spec.split()[0], ' '.join(spec.split()[1:])))
        self.owners.append((os.path.realpath(d), ('new', sid)))
        self.markers.append((kind, target, sid))
        return True

    def owner(self, path):
        """('new', sid) / ('have', sid) of a real path the resolver named, by the longest prefix"""
        best, who = -1, None
        for p, o in self.owners:
            if (path == p or path.startswith(p + '/')) and len(p) > best:
                best, who = len(p), o
        return who


def recipes_of(ini):
    """[(kind, target, spec)] of a source's ini (the shipped copy's when there is one: lhde-import runs those)"""
    p = T.shipped_source_ini(ini.get('source', 'id', fallback='')) if ini.has_section('source') else None
    if p:
        ini = L.read_ini(p)
    return [(k, t, s) for k in ('frames', 'packs', 'aurora') for t, s in (ini.items(k) if ini.has_section(k) else [])]


# ---------------------------------------------------------------- the resolver's verdict
def lhde_theme():
    t = L.tool('lhde-theme')
    if not t:
        L.die('lhde-theme not found (make build/bin/lhde-theme): --inspect asks the resolver which themes are complete')
    return t


def _env(W):
    e = dict(os.environ, LHDE_WINDOWS=W)
    e.pop('LHDE_DATA', None)
    return e


def theme_list(W):
    """[(name, group, title)] of `lhde-theme list` over W"""
    r = subprocess.run([lhde_theme(), 'list'], env=_env(W), capture_output=True, text=True)
    out = []
    for l in r.stdout.splitlines():
        m = re.match(r'^(\S+)\s+(user|shipped|style)\s+(style missing)?\s*(.*)$', l)
        if m:
            out.append((m.group(1), m.group(2), m.group(4).strip()))
    return out


PATH_RE = re.compile(r'(?:~|/)[^\s\[\]]*')


def explain(W, name):
    """{'available', 'complete', 'missing': [[component, why]], 'paths': [real paths]} of `lhde-theme explain NAME` over W"""
    r = subprocess.run([lhde_theme(), 'explain', name], env=_env(W), capture_output=True, text=True)
    lines = r.stdout.splitlines()
    head = next((i for i, l in enumerate(lines) if l.startswith('COMPONENT')), None)
    res = {'available': False, 'complete': False, 'missing': [], 'paths': []}
    if head is None:
        return res
    h = lines[head]
    cs, cf = h.index('SETTING'), h.index('STATUS')
    cfile = h.index('FILE')
    home = os.path.expanduser('~')
    rows = []
    for l in lines[head + 1:]:
        if not l.strip():
            continue
        if not l.startswith(' '):
            rows.append({'comp': l[:cs].strip(), 'status': l[cf:cfile].strip(), 'more': []})
            text = l[cfile:]
        else:
            if rows:
                rows[-1]['more'].append(l.strip())
            text = l
        for p in PATH_RE.findall(text):
            p = p.rstrip('.,:;)/')
            if p.startswith('~'):
                p = home + p[1:]
            if p.startswith('/') and len(p) > 1:
                res['paths'].append(p)
    for row in rows:
        if row['status'].startswith('missing'):
            why = next((m[5:].strip() for m in row['more'] if m.startswith('why:')), row['status'])
            res['missing'].append([row['comp'], why])
    style = next((row for row in rows if row['comp'] == 'visual style'), None)
    res['available'] = bool(style) and not style['status'].startswith('missing')
    res['complete'] = res['available'] and not res['missing']
    return res


def judge(W):
    """{theme: {'title', 'group', 'available', 'complete', 'missing', 'paths'}} over the tree W"""
    out = {}
    for name, group, title in theme_list(W):
        e = explain(W, name)
        e.update(title=title, group=group)
        out[name] = e
    return out


def state(e):
    return 'complete' if e['complete'] else 'incomplete' if e['available'] else 'unavailable'


def better(a, b):
    """theme state b (after) better than a (before)"""
    if b is None:
        return False
    if a is None:
        return b['available']
    return (b['available'] and not a['available']) or (b['complete'] and not a['complete']) or \
        (b['available'] and len(b['missing']) < len(a['missing']))


# ---------------------------------------------------------------- the candidate's parts
def _files(root, prefix, W, wrel):
    """[(path below root, size, new)] of every file below root; new: W/wrel/<path> is not there"""
    out = []
    for r, ds, fs in os.walk(root, followlinks=True):
        ds.sort()
        for f in sorted(fs):
            q = os.path.join(r, f)
            rel = os.path.relpath(q, root)
            if not os.path.isfile(q) or (prefix == '' and rel == 'source.ini'):
                continue
            out.append((prefix + rel, os.path.getsize(q), not os.path.lexists(os.path.join(W, wrel, rel))))
    return out


def _part(pid, kind, title, build, files, **kw):
    d = {'id': pid, 'kind': kind, 'title': title, 'build': build, 'files': len(files), 'bytes': sum(f[1] for f in files),
         'new_files': sum(1 for f in files if f[2]), 'new_bytes': sum(f[1] for f in files if f[2]), 'list': files,
         'styles': [], 'recipes': [], 'themes': []}
    tops = {}
    for p, s, n in files:
        t = p.split('/')[0] if '/' in p else '.'
        a = tops.setdefault(t, [0, 0])
        a[0] += 1
        a[1] += s
    d['dirs'] = tops
    d['installed'] = d['files'] > 0 and d['new_files'] == 0
    d.update(kw)
    return d


def style_info(path):
    """what ut-dump reads from a style's header (format, colours, sizes) and whether it is a known Aero patch"""
    info = {'format': None, 'colours': [], 'sizes': []}
    ut = L.tool('ut-dump')
    if ut:
        r = subprocess.run([ut, path], capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=120)
        for l in r.stdout.splitlines()[:6]:
            m = re.search(r'PACKTHEM_VERSION (\d+)', l)
            if m:
                info['format'] = int(m.group(1))
            if l.startswith('colours:'):
                info['colours'] = l.split()[1:]
            if l.startswith('sizes:'):
                info['sizes'] = l.split()[1:]
    rel = T.style_release(path)
    info['release'] = rel[0] if rel else None
    info['composited'] = T.has_composited(path)
    return info


def style_name(path, W, want=None):
    """the name lhde-import --style gives FILE (as its main() does): NAME, a known Aero patch's, the stem; a stem the tree
    has for another style is refused there, so the first free stem-N is proposed (lhde-import --style FILE NAME)"""
    known = T.known_patch(path) if T.style_release(path) else None
    name = want or (known[2] if known else os.path.basename(path).rsplit('.', 1)[0].lower())
    name = T.STYLE_RENAMED.get(name, name)
    conflict = None
    if not want and not known:
        have = os.path.join(W, 'index', 'styles', name + '.msstyles')
        mine = os.path.realpath(os.path.join(W, 'local', 'themes', name + '.msstyles'))
        if os.path.lexists(have) and os.path.realpath(have) != mine:
            conflict = name
            i = 2
            while os.path.lexists(os.path.join(W, 'index', 'styles', '%s-%d.msstyles' % (name, i))):
                i += 1
            name = '%s-%d' % (name, i)
    return name, conflict


class Candidate:
    """what FILE would bring: parts [(part dict, [(src, overlay rel)])]"""
    def __init__(self, path, kind, W, tmp, name=None):
        self.path, self.kind, self.W, self.tmp = path, kind, W, tmp
        self.parts, self.info, self.pack = [], {}, None
        getattr(self, 'load_' + kind)(name)

    def load_pack(self, _name=None, pack=None):
        P = pack or L.unpack(os.path.realpath(self.path), os.path.join(self.tmp, 'unpack'))
        self.pack = P
        for sid in sorted(d for d in os.listdir(P) if os.path.isfile(os.path.join(P, d, 'source.ini'))):
            ini = L.read_ini(os.path.join(P, sid, 'source.ini'))
            s = ini['source'] if ini.has_section('source') else {}
            files = _files(os.path.join(P, sid), '', self.W, sid)
            styles = [n for n, rel in (ini.items('styles') if ini.has_section('styles') else [])
                      if os.path.isfile(T.ci_path(os.path.join(P, sid), rel))]
            part = _part(sid, 'source', s.get('title', sid), s.get('build', sid), files, styles=styles,
                         recipes=['%s/%s' % (k, t) for k, t, _ in recipes_of(ini)])
            part['_recipes'] = recipes_of(ini)
            self.parts.append((part, [(os.path.join(P, sid), sid)]))
        lp = os.path.join(P, 'local')
        if os.path.isdir(lp):
            files = _files(lp, 'local/', self.W, '.')
            files = [(p, s, not os.path.lexists(os.path.join(self.W, p))) for p, s, _ in files]
            styles = sorted(f[:-9] for f in os.listdir(os.path.join(lp, 'themes'))
                            if f.lower().endswith('.msstyles')) if os.path.isdir(os.path.join(lp, 'themes')) else []
            self.parts.append((_part('local', 'local', 'files dropped in by hand (styles, wallpapers, icons)', 'local', files,
                                     styles=styles), [(lp, 'local')]))

    def load_iso(self, _name=None):
        sources = L.load_sources()
        medium = os.path.realpath(self.path)
        s, img = L.detect(medium, sources, self.tmp)
        if not s:
            L.die('%s: no source matches (%s); lhde-import --source ID names one' % (self.path, img))
        pack = os.path.join(self.tmp, 'pack')
        lines = L.pack_image(s, img, pack, self.tmp, os.path.basename(medium))
        L.write_pack(pack, lines, False)
        self.load_pack(pack=pack)
        self.info['detected'] = s.id
    load_wim = load_iso
    load_dir = load_iso

    def load_style(self, name=None):
        name, conflict = style_name(self.path, self.W, name)
        info = style_info(self.path)
        rel = 'local/themes/%s.msstyles' % name
        files = [(rel, os.path.getsize(self.path), not os.path.lexists(os.path.join(self.W, rel)))]
        links = [(self.path, rel)]
        shell = os.path.join(os.path.dirname(self.path), 'Shell')
        if os.path.isdir(shell):
            files += [('local/themes/%s/Shell/%s' % (name, p), s, n) for p, s, n in _files(shell, '', self.W, 'local/themes/%s/Shell' % name)]
            links.append((shell, 'local/themes/%s/Shell' % name))
        part = _part('style:' + name, 'style', info['release'] or '%s visual style' % name, '4074' if info['composited'] else
                     'xp' if info['format'] == 3 else 'style', files, styles=[name], name=name, conflict=conflict, **info)
        self.parts.append((part, links))
        self.info['style'] = dict(info, name=name, file=os.path.abspath(self.path), conflict=conflict)

    def load_styles(self, _name=None):
        import lhdestyles
        scan = lhdestyles.scan_input(os.path.realpath(self.path), os.path.join(self.tmp, 'styles'))
        rows = lhdestyles.plan(scan, self.W)
        for x in rows['import']:
            name = x['name']
            rel = 'local/themes/%s.msstyles' % name
            files = [(rel, os.path.getsize(x['path']), True)]
            links = [(x['path'], rel)]
            if x['shell']:
                files += [('local/themes/%s/Shell/%s' % (name, p), s, True) for p, s, _ in _files(x['shell'], '', self.W, '-')]
                links.append((x['shell'], 'local/themes/%s/Shell' % name))
            wp = x['wallpaper']
            if wp and not wp.startswith('named, not found'):
                r2 = 'local/wallpapers/%s/%s' % (name, os.path.basename(wp))
                files.append((r2, os.path.getsize(wp), True))
                links.append((wp, r2))
            info = style_info(x['path'])
            self.parts.append((_part('style:' + name, 'style', info['release'] or '%s visual style' % name,
                                     '4074' if info['composited'] else 'xp' if info['format'] == 3 else 'style', files,
                                     styles=[name], name=name, origin=x['origin'], **info), links))
        self.info['skipped'] = [{'origin': o, 'why': 'already there as %s' % n} for o, n, _ in rows['have']] + \
            [{'origin': o, 'why': 'duplicate of %s' % n} for o, n in rows['dup']] + \
            [{'origin': o, 'why': w} for o, w in rows['bad']] + [{'origin': o, 'why': w} for o, w in scan.failed]


def build_overlay(cand, S, only=None):
    """the overlay of the real tree and the candidate's chosen parts, reindexed, with the recipes' markers"""
    O = Overlay(cand.W, S)
    chosen = [(p, ls) for p, ls in cand.parts if not only or p['id'] in only or p.get('name') in only]
    for part, links in chosen:
        for src, rel in links:
            O.add(src, rel, part['id'])
        if part['kind'] == 'source':
            L.import_schemes(S, part['id'], L.read_ini(os.path.join(S, part['id'], 'source.ini')), False) \
                if os.path.isfile(os.path.join(S, part['id'], 'source.ini')) else None
    T.reindex(S, True)
    for part, links in chosen:
        for kind, target, spec in part.get('_recipes', []):
            O.marker(kind, target, spec, part['id'])
        for name in part['styles'] if part['kind'] in ('local', 'style') else []:
            for kind, target, spec in L.style_recipes(S, name):
                if O.marker(kind, target, spec, part['id']):
                    part['recipes'].append('%s/%s' % (kind, target))
    T.reindex(S, True)
    return O, chosen


def inspect(path, W, tmpdir=None, only=None, name=None):
    """the report of FILE against the tree W (the dict the JSON is)"""
    if not os.path.exists(path):
        L.die('%s: no such file' % path)
    kind = kind_of(path)
    if not tmpdir:   # a disc image's WIM can be a gigabyte: on disk (~/.cache/lhde), not in a /tmp that may be memory
        tmpdir = cache_dir()
        os.makedirs(tmpdir, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='.lhde-inspect-', dir=tmpdir)
    try:
        cand = Candidate(path, kind, W, tmp, name)
        if not cand.parts:
            L.die('%s: nothing lhde-import would take (%s)' % (path, kind))
        empty = os.path.join(tmp, 'empty')
        os.makedirs(empty)
        before = judge(W if os.path.isdir(W) else empty)
        O, chosen = build_overlay(cand, os.path.join(tmp, 'after'), only)
        after = judge(O.S)
        themes = []
        for t in sorted(after, key=lambda t: (after[t]['group'] == 'style', after[t]['title'].lower())):
            a, b = before.get(t), after[t]
            used = set()
            for p in b['paths']:
                o = O.owner(os.path.realpath(p) if os.path.exists(p) else p)
                if o and o[0] == 'new':
                    used.add(o[1])
            row = {'name': t, 'title': b['title'], 'group': b['group'], 'state': state(b),
                   'before': state(a) if a else 'unavailable', 'new': better(a, b),
                   'missing': b['missing'], 'sources': sorted(used)}
            themes.append(row)
            for part, _ in chosen:
                if part['id'] in used and row['new']:
                    part['themes'].append({'name': t, 'title': b['title'], 'state': row['state'], 'missing': b['missing']})
        parts = []
        for part, _ in cand.parts:
            p = {k: v for k, v in part.items() if not k.startswith('_')}
            p['chosen'] = any(part is c for c, _ in chosen)
            parts.append(p)
        rep = {'file': os.path.abspath(path), 'kind': kind, 'windows': W, 'sources': parts, 'themes': themes,
               'available': [t['name'] for t in themes if t['state'] != 'unavailable'],
               'new': [t['name'] for t in themes if t['new']]}
        rep.update(cand.info)
        return rep
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def human(b):
    return T.human(b)


def print_inspect(rep, verbose=False):
    k = rep['kind']
    print('%s: %s' % (rep['file'], {'pack': 'a resource pack', 'iso': 'a disc image', 'wim': 'a WIM image', 'dir': 'a Windows directory',
                                    'style': 'a visual style', 'styles': 'downloaded visual styles'}[k]) +
          (' (source %s)' % rep['detected'] if rep.get('detected') else ''))
    print('into the Windows tree %s (nothing written: lhde-import %s imports it)' % (rep['windows'], rep['file']))
    if rep.get('style'):
        s = rep['style']
        print('  style %s%s: PACKTHEM_VERSION %s, colours %s, sizes %s%s' % (
            s['name'], ' (%s)' % s['release'] if s['release'] else '', s['format'], ' '.join(s['colours']) or '-',
            ' '.join(s['sizes']) or '-', ', with CompositedWindow (glass parts)' if s['composited'] else ''))
        if s.get('conflict'):
            print('  the tree has a style %s already: it would be imported as %s (lhde-import --style FILE NAME)' % (s['conflict'], s['name']))
    for p in rep['sources']:
        print()
        print('%s%s  %s (build %s)%s' % (p['id'], '' if p['chosen'] else ' [not chosen]', p['title'], p['build'],
                                         ' -- already installed' if p['installed'] else ''))
        print('  %d files, %s; new: %d files, %s (a file the tree has is kept)' % (p['files'], human(p['bytes']), p['new_files'],
                                                                                   human(p['new_bytes'])))
        for d, (n, b) in sorted(p['dirs'].items()):
            print('    %-14s %5d files %10s' % (d + '/', n, human(b)))
        if verbose:
            for f, s, n in p['list']:
                print('      %s %10s  %s' % ('+' if n else '=', human(s), f))
        if p['styles']:
            print('  styles: %s' % ' '.join(p['styles']))
        if p['recipes']:
            print('  recipes: %s' % ' '.join(p['recipes']))
        for t in p['themes']:
            print('  -> %-14s %-10s %s%s' % (t['name'], t['state'], t['title'],
                                            '; missing: ' + '; '.join('%s (%s)' % (c, w) for c, w in t['missing']) if t['missing'] else ''))
    for x in rep.get('skipped', []):
        print('  not taken: %s: %s' % (x['origin'], x['why']))
    print()
    print('themes after the import:')
    for t in rep['themes']:
        if t['state'] == 'unavailable' and not t['new']:
            continue
        print('  %-22s %-10s%s %s' % (t['name'], t['state'], ' (new)' if t['new'] else '      ', t['title']))


# ---------------------------------------------------------------- the tree's own account
def listing(W):
    """the tree: sources (title, build, files, bytes), local styles, other local directories, themes and their state"""
    out = {'windows': W, 'sources': [], 'styles': [], 'local': [], 'themes': []}
    for sid in T.sources_in(W):
        p = T.source_ini(W, sid)
        ini = L.read_ini(p) if p else None
        s = ini['source'] if ini is not None and ini.has_section('source') else {}
        b, n = T.du(os.path.join(W, sid))
        out['sources'].append({'id': sid, 'title': s.get('title', sid), 'build': s.get('build', sid), 'files': n, 'bytes': b})
    lt = os.path.join(W, 'local', 'themes')
    for f in sorted(os.listdir(lt)) if os.path.isdir(lt) else []:
        if f.lower().endswith('.msstyles'):
            name = f[:-9]
            b, n = T.du(os.path.join(lt, f))
            if os.path.isdir(os.path.join(lt, name)):
                b2, n2 = T.du(os.path.join(lt, name))
                b, n = b + b2, n + n2
            rel = T.style_release(os.path.join(lt, f))
            out['styles'].append({'id': 'style:' + name, 'name': name, 'title': rel[0] if rel else '%s visual style' % name,
                                  'files': n, 'bytes': b})
    for sub in ('wallpapers', 'icons', 'resources', 'fonts', 'schemes'):
        d = os.path.join(W, 'local', sub)
        for x in sorted(os.listdir(d)) if os.path.isdir(d) else []:
            b, n = T.du(os.path.join(d, x))
            out['local'].append({'id': 'local/%s/%s' % (sub, x), 'files': n, 'bytes': b})
    if os.path.isdir(W):
        for t, e in sorted(judge(W).items(), key=lambda kv: (kv[1]['group'] == 'style', kv[1]['title'].lower())):
            out['themes'].append({'name': t, 'title': e['title'], 'group': e['group'], 'state': state(e), 'missing': e['missing']})
    ids = [s['id'] for s in out['sources']]
    out['windows_files'] = any(i not in ('reactos', 'free') for i in ids) or bool(out['styles'])
    out['free'] = 'reactos' in ids
    out['free_pack'] = free_pack_conf()
    return out


def print_listing(d):
    print('%s:' % d['windows'])
    for s in d['sources']:
        print('  %-10s %-8s %5d files %10s  %s' % (s['id'], s['build'], s['files'], human(s['bytes']), s['title']))
    for s in d['styles']:
        print('  %-19s %5d files %10s  %s' % (s['id'], s['files'], human(s['bytes']), s['title']))
    for s in d['local']:
        print('  %-19s %5d files %10s' % (s['id'], s['files'], human(s['bytes'])))
    for t in d['themes']:
        if t['state'] != 'unavailable':
            print('  theme %-16s %-10s %s' % (t['name'], t['state'], t['title']))


# ---------------------------------------------------------------- removing
def remove(W, ids):
    """each ID out of the tree: a source (W/<id>, the frame sets, pack images and aurora scenes its recipes made, the classic
    schemes, made again from the sources that stay), or style:NAME (local/themes/NAME.msstyles, its Shell/ and wallpapers,
    the frame set its recipe made); then the index. The import log says what went."""
    import datetime
    if not os.path.isdir(W):
        L.die('no Windows tree %s' % W)
    have = T.sources_in(W)
    gone = []
    for i in ids:
        G = os.path.join(W, 'generated')
        if i.startswith('style:'):
            n = i[6:]
            f = os.path.join(W, 'local', 'themes', n + '.msstyles')
            if not os.path.isfile(f) or '/' in n:
                L.die('--remove %s: no style local/themes/%s.msstyles' % (i, n))
            targets = [t for k, t, s in L.style_recipes(W, n)]
            os.unlink(f)
            for d in (os.path.join(W, 'local', 'themes', n), os.path.join(W, 'local', 'wallpapers', n)):
                shutil.rmtree(d, ignore_errors=True)
            for t in targets:
                shutil.rmtree(os.path.join(G, 'frames', t), ignore_errors=True)
            L.log('removed style %s (local/themes/%s.msstyles%s)' % (n, n, '; frames ' + ' '.join(targets) if targets else ''))
        else:
            if i not in have or i in T.SPECIAL:
                L.die('--remove %s: no source %s in %s (sources: %s)' % (i, i, W, ' '.join(have) or 'none'))
            p = T.source_ini(W, i)
            ini = L.read_ini(p) if p else None
            rs = recipes_of(ini) if ini is not None else []
            shutil.rmtree(os.path.join(W, i))
            for k, t, s in rs:
                if k == 'frames':
                    shutil.rmtree(os.path.join(G, 'frames', t), ignore_errors=True)
                elif k == 'packs':
                    d = os.path.join(G, 'packs', t.split('/')[0])
                    m = os.path.join(d, 'manifest-%s.ini' % t.replace('/', '-'))
                    if os.path.isfile(m):
                        os.unlink(m)
                    if os.path.isdir(d) and not any(x.startswith('manifest') for x in os.listdir(d)):
                        shutil.rmtree(d)
                else:
                    for f in ('%s.json' % t, 'manifest-%s.ini' % t):
                        if os.path.lexists(os.path.join(G, 'aurora', f)):
                            os.unlink(os.path.join(G, 'aurora', f))
            if ini is not None and ini.has_section('schemes'):   # the classic schemes again, from the sources that stay
                shutil.rmtree(os.path.join(G, 'schemes'), ignore_errors=True)
                for sid in T.sources_in(W):
                    q = T.source_ini(W, sid)
                    if q:
                        L.import_schemes(W, sid, L.read_ini(q), True)
            L.log('removed source %s%s' % (i, ' and what its recipes made: ' + ' '.join('%s/%s' % (k, t) for k, t, s in rs) if rs else ''))
        gone.append(i)
    T.reindex(W)
    with open(os.path.join(W, 'import.log'), 'a') as f:
        f.write('# lhde-import --remove, %s: %s\n' % (datetime.datetime.now().strftime('%Y-%m-%d %H:%M'), ' '.join(gone)))
    return 0


# ---------------------------------------------------------------- the free pack
def free_pack_conf():
    """share/sources/free-pack.conf: version, name, url, sha256 of the published free pack (the Makefile reads it too)"""
    for d in L.source_dirs():
        p = os.path.join(d, 'free-pack.conf')
        if os.path.isfile(p):
            c = {}
            for l in open(p):
                l = l.split(';', 1)[0].strip()
                if '=' in l:
                    k, v = l.split('=', 1)
                    c[k.strip()] = v.strip()
            c['name'] = c.get('name', 'lhde-resources-free-%s' % c.get('version', '0')).replace('$(version)', c.get('version', ''))
            c['url'] = c.get('url', '').replace('$(name)', c['name'])
            return c
    return None


def cache_dir():
    return os.path.join(os.environ.get('XDG_CACHE_HOME') or os.path.expanduser('~/.cache'), 'lhde')


class FetchError(Exception):
    pass


def fetch_free(progress=None):
    """the free pack into ~/.cache/lhde/NAME.zip (FREE_PACK_CACHE's place: a pack there with the right sha256 is used as it
    is), downloaded from its URL only when needed and checked against its sha256; returns the path. Raises FetchError with
    the message for the user (a 404: the pack is not published yet)."""
    import hashlib
    import urllib.error
    import urllib.request
    c = free_pack_conf()
    if not c or not c.get('url') or not c.get('sha256'):
        raise FetchError('no share/sources/free-pack.conf: this lhde does not know where the free pack is')
    os.makedirs(cache_dir(), exist_ok=True)
    f = os.path.join(cache_dir(), c['name'] + '.zip')
    if os.path.isfile(f) and L.sha256(f) == c['sha256']:
        L.log('%s (cached, sha256 checked)' % f)
        return f
    L.log('downloading %s' % c['url'])
    req = urllib.request.Request(c['url'], headers={'User-Agent': 'lhde-import'})
    part = f + '.part'
    try:
        with urllib.request.urlopen(req, timeout=60) as r, open(part, 'wb') as o:
            total = int(r.headers.get('Content-Length') or 0)
            h, n = hashlib.sha256(), 0
            while True:
                b = r.read(1 << 16)
                if not b:
                    break
                o.write(b)
                h.update(b)
                n += len(b)
                if progress:
                    progress(n, total, 'downloading %s' % c['name'])
    except urllib.error.HTTPError as e:
        if os.path.exists(part):
            os.unlink(part)
        if e.code == 404:
            raise FetchError('The free pack %s is not published yet: %s answers 404 (not found). Publishing the release is '
                             'pending. Until then: make free-pack builds it from ReactOS %s\'s ISO, or this wizard installs '
                             'ReactOS\'s ISO itself (ReactOS-0.4.16-i386.iso from reactos.org).' % (c['name'], c['url'], '0.4.16'))
        raise FetchError('%s: HTTP %d %s' % (c['url'], e.code, e.reason))
    except (urllib.error.URLError, OSError) as e:
        if os.path.exists(part):
            os.unlink(part)
        raise FetchError('%s could not be downloaded: %s' % (c['url'], getattr(e, 'reason', e)))
    if h.hexdigest() != c['sha256']:
        os.unlink(part)
        raise FetchError('%s: sha256 %s, not the published %s: not imported' % (c['url'], h.hexdigest(), c['sha256']))
    os.replace(part, f)
    L.log('%s: %s, sha256 checked' % (f, T.human(n)))
    return f


def dump_json(d):
    json.dump(d, sys.stdout, indent=1, sort_keys=True)
    sys.stdout.write('\n')
