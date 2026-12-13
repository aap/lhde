# tools

- `lhde-pack`: a resource pack of raw, unmodified Windows files, from ISOs (or WIMs, Windows directories) by the rules in
  `share/sources/<source>.ini`; `<source>/{system32,themes,fonts,wallpapers}` + `MANIFEST`, as a directory and a `.tar.zst`.
- `lhde-import`: fills the Windows tree (`$LHDE_WINDOWS`, else `~/.local/share/lhde-windows`: `<source>/` as in the pack,
  `local/`, `generated/`, `index/`; docs/LAYOUT.md "The three trees") from a pack (`--pack`), or from an ISO, WIM or Windows
  directory (`--iso`, `--wim`, `--dir`: packed into a temporary pack first, the build detected), a dropped-in style (`--style`),
  a research workspace (`--from-workspace`); then runs the recipes (frame sets, luxshell's pack images, the aurora scenes) into `generated/` with a
  manifest each (`--regenerate` makes all of it again, `--reindex` the symlinks). docs/USAGE.md "Getting the Windows resources".
- `lhde-schemes` (`lhdeschemes.py`): the classic Appearance schemes from a Windows 2000 / XP / Server 2003 medium's
  `HIVEDEF.INF` (or the ISO) into the Windows tree's `local/schemes/` (looked up as `styles/<scheme>.scheme`); lhde-import runs
  it for the sources' `[schemes]` into `generated/schemes/`.
- `lhdeimport.py`: their code (PE resources, the source rules, 7z/WIM/setup-layout readers, the recipes); `lhdetree.py`: the
  Windows tree and its index; `wim0108.py`: build 4015's pre-release WIM format. Installed to
  `$PREFIX/lib/lhde/tools` (the commands to `$PREFIX/bin`).
- Recipe builders run by lhde-import: `msstyles2theme.py` (a classic frame set's PNG cache from a .msstyles),
  `build_aerovision.py` (the vision caption buttons), `build_aero5112.py` (the 5112 frame set from its DWMWindow streams).
- The aurora: `lhdebaml.py` decodes Longhorn's binary XAML (the 2003 dialect of jade.msstyles' PreviewPane.AURORA stream, the
  2004 one of Microsoft.Windows.WCPClient.dll's resources; `lhdebaml.py FILE.baml`, `--list DLL`, `--resource DLL NAME` print
  XAML); `lhdeaurora.py` flattens a scene into its layer list (lhde-import's `[aurora]` recipes, into
  `generated/aurora/<scene>-<source>.json`) and writes examples/aurorademo's C tables from those (`make examples`).

- `lhde-mime` (`lhdemime.py`): which program opens a file type and why: the shared-mime-info database and the MIME
  Applications files read as GIO, xdg-open and flxp read them (`explain`, `list`, `default`, `reset`, `check`; docs/USAGE.md
  "File types and programs"); the default programs by role (`roles`, `role ROLE [APP|none|-]`, `roles apply`: roles.ini and
  `settings.ini [programs]` into the role file; docs/SETTINGS.md "Default programs"; flxp's shell/roles.cpp is the same model). Python rather than C on liblhde: the association code is flxp's C++ shell layer, which has no C
  interface, and reading the same text files again is less than wrapping it; `tests/mime.py` keeps the two in agreement.

- `lhde-firefox`: Firefox's own chrome in the theme's look: a userChrome.css from `share/firefox/userChrome.css.in` with the
  theme's colours and fonts (lhde-theme resolve --shell); under the Longhorn themes the Longhorn navigation of the 2004
  concepts on flxp's Small header and luxwm's glass (the style's Small travel and star art, ut-dump --render), Firefox 4's
  look with its own pictures (`share/firefox/ff4`) without glass or a compositor, or flxp's band (`--look
  longhorn|ff4|explorer`), installed into a closed profile with the prefs it needs (`generate`, `install`, `remove`,
  `profiles`; docs/USAGE.md "Firefox").
  Standard library only; installed to `$PREFIX/bin`.

- `lhde-measure`: what a running session costs per process (CPU, memory, wakeups, GPU engine time), picom's repaints a
  second from an XDamage listener, the battery's watts; `--workload aurora WxH` runs examples/aurorademo over the desktop
  while it measures (docs/USAGE.md "Measuring the desktop"). Standard library only (it speaks the few X requests it needs
  itself); Linux's /proc, FreeBSD's ps and procstat. Installed to `$PREFIX/bin`.

- `start_icons.py`: lhde's own Start button pictures (`Shell.start_icon` = lhde, linux, freebsd: docs/THEME-FORMAT.md
  section 2b), drawn in code and written to `share/icons/flags/NAME-SIZE.png` at 16, 20, 24 and 32 px (`start_icons.py
  [OUTDIR]`); deterministic, so `make check` draws them again and compares with the committed files. Not installed.

ut-dump stays with wuxtheme/; lhde-theme (the resolver's command line) with liblhde/.

Both `lhde-pack` and `lhde-import` write file annotations (extended attributes, docs/ANNOTATIONS.md; `--no-annotate` to skip);
`lhde-import --annotate` adds them to an existing tree.
