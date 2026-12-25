# Using lhde

Names: **luxwm** is the window manager; **luxshell** is the Lua/cairo Avalon-style shell (taskbar, sidebar, tiles, toasts,
context menus, settings flyout; its windows have the X class `luxshell`, its log lines start with `luxshell:`); **flxp** is the
Win32-style Explorer, classic taskbar with XP's start panel, desktop and Display Properties, built on the **wux** win32 layer.
Shared pieces: the theme files (docs/THEME-FORMAT.md), `settings.ini` (docs/SETTINGS.md), liblhde, which finds every file
through the three trees (docs/LAYOUT.md). Programs run uninstalled from `build/bin` (and `build/examples`), or from `$PREFIX/bin`.

## When something looks wrong: where does this pixel come from?
Start here. lhde keeps its files in three trees (docs/LAYOUT.md "The three trees"), and one command says which file every
visible part of a theme comes from:
```
lhde-theme explain                  the selected theme (with its unsaved changes), one row per component
lhde-theme explain aero5112         another theme
lhde-theme dirs                     the three trees with their sizes, and the search order
lhde-theme find style jade4074      one file by kind (theme style scheme frames pack navbar icons wallpaper fonts resources
lhde-theme find frames/jade4074-classic/caption_1.png        source), or by its relative name
lhde-theme resolve aero5112 --why   every theme key and where its value came from (file, base, current, default, fallback + reason)
```
`explain` prints, for the visual style (+ colour scheme for Windows Classic), the glass and the classic frame set, the taskbar,
the shell pack (+ the imageres it was cut from), the start menu, the navigation bar (its layout file and art), the icon recipe
(+ the DLLs it reads), the wallpaper, the fonts and the build's resources: the setting, a status (`ok`, `off`, or
`missing -> fallback X` with the reason) and the file with its tree in brackets:

| tree | where | what | may I edit it? |
| --- | --- | --- | --- |
| `[shipped]` | `$PREFIX/share/lhde` (code: `$PREFIX/lib/lhde`) | our text: theme files, navbar layouts, icon recipes, frame-set `theme.ini`, pack `shell.lua` | no: `make install` overwrites it; copy the file into `~/.config/lhde/<same path>` and edit that |
| `[windows]` | `~/.local/share/lhde-windows` | the Windows files of each build (`<build>/system32, themes, fonts, wallpapers`), `local/` (dropped in), `generated/` (frame and pack PNGs) | no: `lhde-import` fills it; `generated/` may be deleted (`lhde-import --regenerate`) |
| `[system windows]` | `$XDG_DATA_DIRS/lhde-windows` (`/usr/local/share/lhde-windows`) | the same for every user of a whole-system install, read after yours (docs/BUILDING.md "A whole-system install and a display manager") | no: root imports into it (`LHDE_WINDOWS=/usr/local/share/lhde-windows lhde-import ...`); your own imports go to yours, which wins file by file |
| `[user]` | `~/.config/lhde` | `settings.ini`, your `themes/`, and any shipped file you override under its own name | yes |
| `[source tree]` | `<tree>/share` | the shipped text when running from a build tree | yes (it is the repository) |

Typical answers: a wrong frame -> the `frames` rows (which set, its `theme.ini`, its PNGs and the recipe that made them; glass
sets of the 4042-4093 styles are read live from the `.msstyles`); a wrong taskbar or start orb -> `shell pack` (the pack's
`shell.lua`, its images in `generated/packs/<build>` and the imageres they came from); a wrong icon -> `icons` (the recipe and
the DLL). Logs: a session's are in `$XDG_RUNTIME_DIR/lhde-session<DISPLAY>/` (below), the lab's in `${TMPDIR:-/tmp}/lhdelab<DISPLAY>/`.

## Three ways to run it

| | Where it appears | Interactive | Command |
| --- | --- | --- | --- |
| headless | nowhere (Xvfb, `LAB=:2` by default), screenshots only: the test bench | no | `session/lab.sh start`, `session/lab.sh shell`, `session/lab.sh shot out.png` |
| nested | a 1280x800 Xephyr window on your desktop | yes, click into it | `lhde-session start --nested [THEME]` (the first free display from `:2`), or `LAB=:3 session/lab.sh start xephyr` |
| real | an X server of its own on `:1`, virtual terminal 8 | yes, full speed, GPU glass | log in on a console (Ctrl+Alt+F8) and run `lhde-session start [THEME]` |
| display manager | the X server a display manager (LightDM) starts | yes, as real | choose the session "lhde" at the login screen: it runs `lhde-session xsession` (docs/BUILDING.md "A whole-system install and a display manager") |

Each display belongs to one of them: the real session to `:1`, the lab and the scripted tests to `:2` (`LAB=:N` picks another),
so neither restarts the other's window manager.

**The lab** (`session/lab.sh start [xephyr] | ensure | shell [on|off] | demo | shot [FILE] | theme NAME | restart-wm |
restart-picom | stop`): luxwm (`LAB_WM=fvwm` for an fvwm2 session with `lab.fvwm2rc`), picom with `session/picom-glass.conf`
(xrender backend with gaussian blur; `LAB_BACKEND=glx`), the mock wallpaper, and the theme `aero4074` (`LAB_THEME=NAME` another;
`lhde-theme list` names them). `LAB_PICOM=0` starts it without picom (`start`/`ensure`/`restart-picom` just say so); luxwm then
shows the theme's classic frame set. `LAB_WMARGS=""` starts luxwm without `-d` (its debug log). `shell` starts luxshell
(`LAB_SHELL_DESKTOP=0`: without its desktop layer), `demo` two terminals (`$LAB_TERM`, default xterm) and the extendframe window.
`restart-wm` restarts luxwm from the build tree (with `LAB_THEME` set, that theme becomes the session's); `stop` ends every
process whose `DISPLAY` is the lab's, then its X server. `session/hovertest.sh [DIR]` scripts the caption buttons' hover and press
states on the lab and saves zooms.

## Installing Windows files (luximport)
The easy way: **Install Windows Files** (`luximport`, also Display Properties > Appearance > **Install...**), a wizard in the
manner of XP's installers over `lhde-import`, which does the work as a child process run as you (never as root; luximport
refuses to start as root and writes nothing itself):

1. **Welcome**: what the wizard is for, and what your Windows tree holds now (its sources and styles, how many themes are
   complete). With nothing installed it says so: lhde then draws its own plain look.
2. **What do you want to do?** Install files from a disc image, a resource pack or a visual style; download lhde's free
   resources; or see or remove what is installed.
3. **Choose the Windows files**: type a path or Browse (the shell's Open dialog). It reads a disc image (`.iso`) or WIM of
   Windows 2000, XP, Longhorn, Vista or ReactOS, a folder holding an installed Windows, a resource pack (`.zip`, `.tar.zst`,
   `.tar.xz` or its folder: below, and the two packs of docs/BUILDING.md "The free resources" and "Your own pack"), a visual
   style (`.msstyles`), a `.zip`, `.rar` or `.7z` of downloaded styles, or their folder. Next looks at it
   (`lhde-import --inspect FILE --json`): nothing is installed yet; a disc image takes a minute or two, as its files are read.
4. **What the file holds**: a tree, a check box per source (one build, or the pack's `local/`) or style, cleared for what is
   installed already; under each its build, the themes it makes available or more complete (complete, or which part is still
   missing: "incomplete: no wallpaper"), and its files by folder with what is new to your tree. Below, the selection's size and
   themes. The verdict is liblhde's own (below) with everything selected.
5. **Installing**: `lhde-import` with the chosen sources (`--only`), a progress bar driven by its `@progress` lines (files
   copied, recipes run) and its log. When it is done the wizard goes on by itself.
6. **Completing**: the themes now available (those that are new or more complete marked) and **Open Display Properties**,
   which opens the Appearance tab. Display Properties reads its lists again when a wizard it started ends.

**See or remove what is installed** lists the tree's sources and the styles dropped in by hand (name, build, size,
description) with **Remove** (`lhde-import --remove ID`: the source's directory, the frame sets, pack images and aurora scenes
its recipes made; the classic schemes are made again from the sources that stay). **Download lhde's free resources** says
what the free pack gives (ReactOS's shell files, fonts and four styles, the free themes' photos) and Next downloads it
(`lhde-import --fetch-free`: from the URL in `share/sources/free-pack.conf`, checked against its sha256, kept in
`~/.cache/lhde/`); while the release is not published the download answers 404 and the wizard says that publishing it is
pending (docs/BUILDING.md "The free resources" builds the pack from ReactOS's ISO meanwhile, or the wizard installs that ISO
itself). `luximport FILE` starts on the file page with FILE, `luximport --installed` and `luximport --free` on those pages.

The same from the command line:
```
lhde-import --inspect FILE [-v]        what FILE holds and what installing it would give (-v: every file; --json: the wizard's)
lhde-import --inspect FILE --only xp   the same with only some of its sources chosen
lhde-import --pack FILE --only xp,local --progress
lhde-import --list [--json]            what the tree holds (--json: with every theme's state)
lhde-import --remove 2k                a source out of the tree (style:NAME: a style of local/themes)
lhde-import --fetch-free               the free pack, downloaded, checked, installed
```
**How the inspection judges.** Nothing is written to the Windows tree: the tree as it would be after the import is an overlay
in a scratch directory (symbolic links to the tree's files and to the file's, the outputs of the recipes the import would run
as their manifests), and `lhde-theme explain THEME` over it is the verdict for every theme: **complete** when no component of
it is missing, **incomplete** when its visual style is there but something else is not (the line says what), **not
available** without its style. A theme is listed under a source when its explanation names a file of that source and it is
better than before. A file the tree has already is kept by the import (below), so it counts as installed.

## Getting the Windows resources (lhde-pack, lhde-import)
lhde ships no Microsoft files. Everything Windows-made (visual styles, DLLs for icons and art, fonts, wallpapers) comes from the
user's own copies, in two stages below; the wizard above is the same two stages behind a window.

**Needs:** Python 3 with Pillow (`lhde-import`, `lhde-pack` and `lhde-schemes` are Python; the recipes write their PNGs with
Pillow), 7z (ISOs, WIMs, the compressed `*.XX_` files of an I386/AMD64 layout; cabextract also does those), tar with xz, or zstd
when it is installed, for resource packs, and the built `ut-dump` and `lhde-theme` (`build/bin` or PATH). On Void Linux
`xbps-install -S python3 python3-Pillow 7zip cabextract xz tar`; other distributions need the equivalents (docs/BUILDING.md "Building"
has the whole list).

The short way, from the top-level Makefile, to a clean Windows tree (`$LHDE_WINDOWS`, else `~/.local/share/lhde-windows`; each
target first deletes it through `lhde-import --clean`, which asks on the terminal, or without asking with `CLEAN=1`):

| make target | what it imports | what then resolves |
| --- | --- | --- |
| `install-resources-free` | the free sources alone: ReactOS 0.4.16's files and the free themes' photos, from the free pack lhde publishes (downloaded into `~/.cache/lhde` and checked by its sha256; `FREE_PACK=FILE` names a copy), or from ReactOS's boot CD when there is one (`LHDE_REACTOS_ISO=FILE`, else the newest `~/lib/windows_isos/ReactOS-*.iso`; the photos then from `FREE_WALLPAPERS=DIR`); docs/BUILDING.md "The free resources" | `classic`, `lunar`, `modern`, `mizu`, `lautus` complete; every other theme as classic with ReactOS's icons, fonts and art (docs/THEME-FORMAT.md section 6) |
| `install-resources-windows PACK=lhde_winthemes.zip` | the small Windows pack alone (an essentials pack, below) | the shipped Windows themes |
| `install-resources-full PACK=lhde_wintheme_full.zip` | the free resources (as above), then the whole Windows pack (a museum pack) | everything (the Windows files win where both have one) |

`lhde_winthemes.zip` and `lhde_wintheme_full.zip` are only default names for packs lhde does not supply: `lhde-pack --zip`
writes `NAME.zip` beside the tarball; the tarball or the pack directory works the same.

1. **`lhde-pack`** (once, by whoever has the ISOs): the raw, unmodified files each source needs, by the rules in
   `share/sources/<source>.ini`, into a resource pack. Two **profiles**:
   - `--profile essentials` (the default): only what a list of themes needs, small enough to hand to others. The themes are the
     shipped ones (`share/themes/*.theme`, not `.todo`) or `--themes a,b,c`. The file set is not a list kept by hand: the pack is
     imported into a scratch tree and, for each theme, `lhde-theme explain --files NAME` names the Windows files the resolver
     reads (its visual style with Luna's `Shell/` colour schemes, the styles and DLLs its frame sets and pack images are made
     from (the recipes' manifests name them), the DLLs of the icon recipe's `pe:` references, the wallpaper, the build's fonts
     directory, the DLLs flxp, luxnav and luxshell open: shell32, browseui, explorer.exe, shellstyle, comctl32, themeui,
     imageres, logonui, and `setup/hivedef.inf` for a classic scheme); the union is packed whole (DLLs are never cut). A build no
     theme needs is left out entirely; only referenced styles are kept (one Luna, XP's, and `luna4051` for the classic Luna frames).
   - `--profile museum`: every file of every source (archaeology, and the input from which essentials is made).
   ```
   tools/lhde-pack --isos DIR --out ~/packs                                   # essentials for the shipped themes, from the ISOs
   tools/lhde-pack --themes luna,jade4074,classic --isos DIR --out ~/packs    # essentials for three themes
   tools/lhde-pack --profile museum --isos DIR --out ~/packs                  # everything
   tools/lhde-pack --from-pack ~/packs/lhde-resources-DATE --out ~/packs      # re-profile a museum pack: no ISO is read (seconds)
   tools/lhde-pack --from-tree --out ~/packs                                  # the Windows tree you run on, local/ included
   tools/lhde-pack --from-tree --profile museum --out ~/packs                 # all of it
   tools/lhde-pack --isos DIR --sources 4074,5048,xp --profile museum         # a subset; --all adds 4074r2
   tools/lhde-pack --medium 4074=DIR/WINDOWS --sources 4074                   # an extracted Windows directory instead of the ISO
   tools/lhde-pack --list                                                     # the sources and whether their ISO was found
   ```
   `--from-pack` takes a pack directory or its tarball and reads nothing else; from ISOs, essentials makes the museum pack
   first (in `--tmp`, about 400 MB, deleted after) and profiles it, so both ways give the same pack. `lhde-theme explain --files`
   must be built (`make build/bin/lhde-theme`); it is also what you run to see what one theme reads:
   `lhde-theme explain --files luna` (one real path per line, relative to the Windows tree).
   **`local/`** (the files dropped in by hand: RealAero, the Aero reconstruction `realaero.msstyles` that `aero4074` and `aerovision`
   use, other styles from `lhde-import --style`, hand-copied schemes, resources, fonts, wallpapers, icon packs) is a source of
   its own in both profiles: the pack's `local/` mirrors the Windows tree's `local/` (default the tree's own, `$LHDE_WINDOWS`;
   `--local DIR` another, `--no-local` none; with `--from-pack` the tree's only when the pack has no `local/`), its MANIFEST lines
   have the source `local` and the in-image path `local:<path>`. museum takes all of it; essentials what a theme's
   `explain --files` names (a style of `local/` is named as `local/themes/NAME.msstyles`). `--from-tree [DIR]` takes the files
   from a Windows tree instead of the media: its `<source>/` directories are packed as they are (the MANIFEST's in-image path is
   `tree:<path>`, the tree does not record the image's), so a pack made from the tree a desktop runs on reproduces its themes.
   Output: `lhde-resources-<date>[-essentials]/` with `<source>/{system32,themes,fonts,wallpapers}/`, `<source>/source.ini`, `MANIFEST`
   (sha256, size, pack path, source, medium:in-image path; its `# profile:` and `# themes:` header lines say which profile and
   themes made it) and the tarball `.tar.zst` (`.tar.xz` without zstd); with `--zip` also `NAME.zip` (no hard links, no
   annotations: larger, and lhde-import annotates on import). `lhde-import --pack` takes either profile unchanged.
   **Identical files are stored once** (both profiles): files with the same sha256, within or across builds (Trebuchet,
   Tahoma, comctl32 repeat through the builds), are hard links in the pack directory (relative symlinks where the file system
   has no hard links), `tar` stores them once, and `lhde-import --pack` copies every path as a normal file of its own (the
   Windows tree has no links). A hard link is one inode, so one set of extended attributes: the pack's annotation names the
   first path, the MANIFEST (one line per path) is the authority, and lhde-import annotates each imported file by its own
   path. Sources: 4015 (pre-release WIM 1.8.1), 4042 (Lab06), 4042main, 4051, 4053, 4066 (I386 layout, `*.XX_` expanded), 4074,
   4074r2 (not default), 4093, 5048, 5112, xp (Windows Server 2003 R2 x64 CD1: XP's Luna with its three schemes' shellstyle.dll,
   shell32, explorer, fonts, wallpapers), 2k (Windows 2000), reactos and free (neither default; below). Adding a file or a
   build is editing or adding an ini.
   **reactos** is the free source (ReactOS 0.4.16's boot CD, `ReactOS-0.4.16-i386.iso`, GPL/LGPL): its shell32, browseui,
   comctl32, themeui and explorer.exe keep Windows' resource ids, so the xp and 2k icon recipes and flxp's art by id have a
   free stand-in; its fonts (Tahoma, Microsoft Sans Serif, Marlett, Trebuchet MS, Verdana, ... under the Windows file names,
   free faces); four visual styles (`styles/lunar`, `modern`, `mizu`, `lautus`). The CD carries the live
   system as a plain `reactos/` directory (layout `live`), read with 7z like a WIM's Windows directory; `explorer.exe` 0.4.x
   tells it apart. `lhde-import --iso ReactOS-0.4.16-i386.iso` (or `--dir` on an installed or extracted ReactOS) imports it
   into `lhde-windows/reactos/` (about 31 MB). **free** is no Windows build: the wallpapers of the four ReactOS themes, photos
   from Pexels under the Pexels licence (free to use, pexels.com/license), chosen by aap, with a `LICENSE.txt` naming each
   photographer and page (share/sources/free-wallpapers-LICENSE.txt, an in-image path `share:FILE` being lhde's own file
   beside the ini); its medium is a directory holding the downloads (layout `tree`: `lhde-pack --medium free=DIR`,
   `lhde-import --dir DIR --source free`), of which only the four files the ini names are taken, into
   `lhde-windows/free/wallpapers/`. Nobody needs the ISO or the photos: these files are free, and lhde publishes both
   sources as the free pack `lhde-resources-free-3.zip` (10 MB, with ReactOS's licence texts and a LICENSE note; `make
   free-pack` builds it from the CD and the photos, reproducibly), which `make install-resources-free` downloads and imports
   (`lhde-import --pack` on it gives the same tree as `--iso` on the CD and `--dir` on the photos). Not taken: ReactOS's
   wallpapers (three of them are CC BY-NC; a tree imported from an earlier pack or the CD keeps its `reactos/wallpapers/`,
   as an import deletes nothing), its classic schemes (its hive has Vista's `New Schemes`
   form, which lhde-schemes does not read: the built-in Windows Standard stands in), its cursors (user32 resources; lhde
   uses X cursors), and Blackshade, which ReactOS's source tree has only as the unbuilt sources of a style
   (`media/themes/Blackshade`, a placeholder its build skips): there is no blackshade.msstyles to import.
   **What the free baseline shows**, and what needs XP's files: Windows Classic and the four ReactOS styles with ReactOS's
   icons, fonts and Marlett; the classic start button with flxp-taskbar's own flag (XP's or 2000's explorer.exe give theirs);
   the Explorer's XP task pane (the web view's Places / Details sections) in the classic look, as XP itself shows it under a
   style that has no shellstyle.dll: ReactOS implements no web view (its DefView has no task pane, browseui says "We don't
   support WebView") and ships no shellstyle.dll, and its styles' ExplorerBar images are placeholders (flat fills), so flxp
   draws the classic sections in the style's system colours, with the chevrons drawn after XP's. The Luna task pane (the
   blue, olive or silver gradient, the white-to-colour section headers, the round chevrons) needs XP's Luna and its
   `Shell/<colour>/shellstyle.dll`; with Luna imported but no shellstyle.dll (a Longhorn build's copy) flxp draws that look
   itself from the colour scheme. ReactOS's Modern style loads here although XP rejects it ("Light_Button_BMP missing": its
   bitmaps carry BITMAPV5 headers, which XP's uxtheme does not read and wuxtheme does).
   Sizes (the tarball as `tar` + `xz -9e`): **museum** 418 MB raw (377 MB stored once), 57 MB compressed; **essentials** for the
   14 shipped Windows themes 169 MB raw (164 MB stored once), 36 MB compressed, in 5 builds (4051 4074 5048 5112 xp) and the 2k
   icon DLLs. About 20 s from the ISOs, 10 s `--from-pack` (the tarball's xz is most of it).
   Themes that need a file no medium has (`aero4074`, `aerovision`: `realaero.msstyles`, "The Aero patches for 4074" below) are complete in a pack made where
   that file is in the Windows tree's `local/` (above); otherwise they report it missing in `lhde-theme explain`, and the style
   goes in with `lhde-import --style` (below).
2. **`lhde-import`** (every user): the pack into the Windows tree (`$LHDE_WINDOWS`, else `~/.local/share/lhde-windows`;
   docs/LAYOUT.md "The three trees"):
   ```
   lhde-import --pack lhde-resources-DATE.tar.xz               # or the directory
   lhde-import --style ~/aero.msstyles realaero                # a style dropped in by hand (RealAero: aero4074, aerovision);
                                                               # NAME is the style's name for the themes; without it the file's stem
                                                               # is used and printed, and a stem that is a source's style is refused
   lhde-import --style ~/styles/Royale/Royale.msstyles royale  # an XP style with its Shell/ directory beside the file: both go in
   lhde-import --styles ~/Downloads/xp-themes [-n]             # every style of a downloaded folder ("Adding a directory of styles")
   lhde-import --icons DIR NAME [--licence FILE]               # a free icon pack ("Icon packs" below)
   lhde-import --regenerate                                    # delete generated/ and make it again from the imported files
   lhde-import --reindex                                       # make index/ again (after moving files by hand)
   lhde-import --list
   lhde-import --clean [--yes]                                 # delete the Windows tree (asks first; --yes: does not)
   ```
   Each `<source>/` of the pack is copied as it is to `~/.local/share/lhde-windows/<source>/` (`system32/` with shell32,
   imageres, explorer, browseui, comctl32, themeui, shellstyle, uDWM; `themes/` = the build's Resources/Themes; `fonts/`,
   `wallpapers/`, `source.ini`); a style dropped in by hand goes to `local/themes/` (its `Shell/` directory, the task pane's
   shellstyle.dll per colour scheme, with it when it lies beside the file) and then shows on Display Properties' Appearance tab
   ("Windows and buttons") beside the styles the shipped themes use; choosing it there gives "THEME (Modified)" with the
   style's own frames (its frame set when it has one, as an Aero patch does, else its own decorations), choosing the theme's
   own style again takes the change back, and Save As on the Themes tab makes it a theme of its own. The pack's `local/` goes
   to the tree's `local/` (indexed as if dropped in by hand, and the recipes of its styles run: realaero's frame sets, the
   frame set of any other style with 4074's CompositedWindow parts). `index/` holds the names the programs ask
   for, as relative symlinks: `styles/<name>.msstyles` (build-qualified: jade4074, slate4051, aero5112, luna = XP's own, whose
   `styles/luna/` is XP's `themes/Luna/` with `Shell/<Scheme>/shellstyle.dll`; luna4051 / luna4074 = Longhorn's copies),
   `resources/<source>`, `fonts/<source>`, `wallpapers/<source>`, `icons/<pack>`, `frames` and `packs` (-> `generated/`). Then the recipes of
   each source run: frame sets (CompositedWindow streams, `msstyles2theme.py`, 5048's uDWM bitmaps, `build_aero5112.py`,
   `build_aerovision.py`) and luxshell's pack images (imageres PNGs, shell32 icons, start panels, the 5112 taskbar) into
   `generated/frames/<set>/` and `generated/packs/<build>/`, and the aurora scenes as layer lists (`[aurora]`: Jade's
   PreviewPane.AURORA stream and Microsoft.Windows.WCPClient.dll's desktopaurora.baml, decoded by `tools/lhdebaml.py`) into
   `generated/aurora/<scene>-<source>.json` (indexed as `aurora/`), each with a manifest naming its inputs and their sha256.
   `make examples` builds examples/aurorademo from `aurora/previewpane-4074.json` and `aurora/desktop-4074.json`. The DLL
   is in the 4066, 4074, 4074r2 and 4093 recipes (a museum pack has it; an essentials pack does not, as no theme reads it); a
   tree imported before it was there gets it, and the desktop aurora, with `lhde-import --iso longhorn4074.iso` (files that
   are there are kept, the recipes run again).
   **Files that are already there:** without `--force` a file that exists in the Windows tree is kept as it is, whatever its
   size or contents (also one you changed by hand), and each step says how many it copied and kept (`4074 (...): 2 files copied,
   43 kept`); with `--force` every file is written again from the pack, the style or the icon pack. So an import run twice
   changes nothing the second time. Two things are not copies and follow their inputs instead: a source's `source.ini` is
   always the pack's, and the recipes make their frame sets, pack images and aurora scenes again on every run (each manifest
   records the sha256 of the files it was made from; `--regenerate` remakes all of `generated/`). The same rule holds for the
   classic schemes in `generated/schemes` and the `.ico` files of `--icons`.
   Developer paths through the same rules: `lhde-import --iso FILE`, `--wim FILE`, `--dir WINDOWS-DIR` detect the build from
   explorer.exe's version (6.5.40xx Longhorn, 6.0.5048/5112, 6.0.3790 Server 2003, 5.0 Windows 2000) and the layout, pack into a
   temporary pack and import it (`--source ID` skips the detection). `--from-workspace DIR` copies aap's research workspace
   (`~/fun/longhorn`; the demo wallpapers of aero4074 and aerovision come only from there; they land in `local/`).
3. **Classic schemes** (Display Properties > Appearance > "Windows Classic style": Windows Standard, Windows Classic, Brick, ...,
   High Contrast; docs/THEME-FORMAT.md section 2a): the `xp` and `2k` sources carry the medium's `HIVEDEF.INF` (the default
   user hive's setup data) and lhde-import turns its `Control Panel\Appearance\Schemes` values into
   `generated/schemes/<scheme>.scheme` (looked up as `styles/<scheme>.scheme`). The stand-alone importer reads them straight
   from an ISO (7z) or an extracted `HIVEDEF.INF` into `local/schemes/`:
   ```
   tools/lhde-schemes "Windows Server 2003 R2 Enterprise Corp x64 CD1.iso"   # -> ~/.local/share/lhde-windows/local/schemes
   tools/lhde-schemes --windows /tmp/scratch-windows --force I386/HIVEDEF.INF
   ```
   22 schemes (XP, Server 2003 and Windows 2000 have the same ones), the "(large)" / "(extra large)" variants as the font sizes of
   their scheme. Without any, "Windows Standard" is the built-in classic colours.

### Adding a directory of styles
Third-party XP visual styles usually come as a folder per style (`NAME.msstyles`, a `Shell/` directory with the task pane's
`shellstyle.dll` per colour scheme, a `.theme` file, wallpapers, icons, fonts) or as a self-extracting installer (`NAME.exe`:
7-Zip, RAR, zip or NSIS archives). `lhde-import --styles DIR` takes every style below a downloaded folder of them into the
Windows tree, each as `lhde-import --style FILE NAME` would:
```
lhde-import --styles ~/Downloads/xp-themes -n       # the dry run: what it would import, under which names, and what it skips
lhde-import --styles ~/Downloads/xp-themes          # then for real (into $LHDE_WINDOWS, else ~/.local/share/lhde-windows)
```
- **What it reads.** Every `*.msstyles` below DIR, and the ones inside `.zip`, `.rar`, `.7z`, `.exe` and `.cab` files: 7z
  unpacks each archive into a fresh scratch directory (unrar the RAR ones when it is installed: 7-Zip builds without the RAR
  codec, Void's among them, cannot unpack RAR 2.9's method), and archives inside archives are opened too, three deep. Nothing
  from DIR is ever run, and DIR is not written. An `.exe` that 7z opens only as a program (an installer of another kind) is
  reported as one that would not open.
- **What it takes.** The style as `local/themes/NAME.msstyles`; its `Shell/` directory when one lies beside the file (as
  `local/themes/NAME/Shell/`, the colour folders spelled as the style spells its colour schemes, `shellstyle.dll` in lower
  case); the recipes that read NAME (only `realaero` has some; a RealAero file is called `realaero` whatever its stem). From a `.theme` file beside the style (in its folder or the
  one above) whose `[VisualStyles] Path` names it, the wallpaper it names, when the download has that file: into
  `local/wallpapers/NAME/`, which the Desktop tab lists under the style's name.
- **What it ignores.** Everything else: what a `.theme` says besides the wallpaper (the colour scheme and size, chosen on the
  Appearance tab instead; icons, cursors, sounds, screen saver), fonts, icons, logon screens, `uxtheme.dll` patchers and other
  programs, screenshots. A file named `.msstyles` that is no visual style (no `TEXTFILE` resource), or that `ut-dump` cannot
  open, is listed and left out.
- **Names.** NAME is the file's stem made a name: lower case, every run of other characters one `-` (`Aero Style
  (Glass).msstyles` is `aero-style-glass`; letters of other scripts are kept). Two different styles with the same stem, or a
  stem the Windows tree already has for another style (a source's `luna`), each get the name of the nearest folder they came
  from that says more than the stem (`Sentinel_A/Sentinel.msstyles` and `Sentinel_B/...` are `sentinel-a` and `sentinel-b`),
  else `-2`, `-3`. A name ending in `-xp` gets `-vs` (the style list hides `-xp` names, the retired backports). The Appearance
  list shows a style's own display name, not NAME.
- **Duplicates.** The same file (sha256) is taken once: a second copy in DIR is skipped, and so is a style the tree has
  already, a source's or one imported before, so a second run imports nothing new (with `--force` the files of the styles
  imported before are written again).
- **The summary** at the end counts the styles imported (with a `Shell/`, with a wallpaper), those already in the tree, the
  duplicates, the files not taken, the archives that would not open, and the directories and archives without a style
  (reported per item of DIR, and per item of a folder that only collects several).
- **Licences.** The styles are their authors' work under their own terms (often "personal use only", sometimes naming a
  patched `uxtheme.dll`); importing them is the user's act, as with the Windows files, and nothing of them belongs in a resource
  pack meant for others (`lhde-pack --from-tree` packs `local/` too: `--no-local` leaves it out).

### The Aero patches for 4074
Microsoft's Aero theme for the M7 builds of pre-reset Longhorn was never released. What exists are "Aero patches": visual
styles others made by replacing resources in Microsoft's 4074 styles, so Microsoft's art underneath: lhde cannot ship any of
them, in the repository or in the free pack; you download them yourself and import them with `lhde-import --style`. The
importer knows these files by their sha256 (`tools/lhdetree.py` `AERO_PATCHES`) and writes which one a file is into its
annotations (`user.lux.author`, `user.lux.desc`, `user.lux.source`: docs/ANNOTATIONS.md) and into the frame sets' `manifest.ini`
(`[about]`); `lhde-theme explain` shows both:

| Patch | Author | Where | sha256 (start), size | lhde's name |
| --- | --- | --- | --- | --- |
| RealAero pre-0.1, 0.2, 0.3 | Lucas Brooks | BetaWiki, longhorn.ms (the releases below) | below | `realaero` |
| TWIWMTB Aero | BOFH | longhorn.ms `dwm-aero-theme-for-4074.rar` ("DWM Aero theme for 4074" of the "Aurora & Aero" article, from the TWIWMTB modded 4074 image): `Aero/Aero.msstyles` and `Explorer Glass.txt`, both dated 2004-08-04 | `75d2a14b37863cd4`, 6,422,672 bytes | `twiwmtb-aero` |

An `.msstyles` the importer does not know that carries the private Aero's DemoCheck path (`\\cloak2\drop\bin\enlist.txt`, also
in Microsoft's own 5048 `aero.msstyles`) together with 4074's CompositedWindow class is "an Aero patch for 4074 (unknown)",
with no author named: RealAero, TrueAero and their kin carry both. A Jade-based patch such as TWIWMTB's carries no DemoCheck and
is known only by its hash.

**RealAero** (https://betawiki.net/wiki/User:Lucas_Brooks/RealAero) is Lucas Brooks' reconstruction of the private Aero,
made for build 4074 x86fre. It builds on the same author's TrueAeroPlus (2021-05-26) and, by its 0.2 readme, takes some
resources from TrueAero and TWIWMTB's Aero. `aero4074` and `aerovision` are drawn with it, and lhde's `realaero` frame set
(`share/frames/realaero/theme.ini`: insets, the Explorer and maximised rows, the button places) is fitted to its pre-0.1
release:
```
lhde-import --style aero.msstyles realaero    # NAME may be left out: a known patch is recognised and gets its name
lhde-theme explain aero4074                   # the visual style row names the release ("RealAero 0.2 by Lucas Brooks")
```
`--style` copies it to `local/themes/realaero.msstyles` and makes the frame sets `realaero` (the CompositedWindow PNG streams
under luxwm's names) and `aerovision` (its caption buttons, `tools/build_aerovision.py`).

| Release | Where | sha256 (start), size | What changed (frames lhde draws) |
| --- | --- | --- | --- |
| pre-0.1 | longhorn.ms `aero-4074.zip` (the file dated 2021-10-08; 0.1 itself is of 2021-10-23) | `fa153e6b15ad7682`, 7,192,720 bytes | the release lhde's `realaero` frame set is tuned to and the frame regression renders |
| 0.2 | BetaWiki, pre-release of 2021-11-10 (`aero.msstyles`, `desksrv.dll`, readme, decompiled source) | `a8e100222f45dbba`, 7,127,184 bytes | six CompositedWindow streams: SMFRAME, SMCLOSEBTN, BORDERONLY (tool and borderless windows, which luxwm does not draw from these), LGFRAMEEXPLORER (the Explorer plate's highlight arc redrawn, alpha a little lower), LGFRAMEMAX and LGFRAMEMAXEXPLORER (now 801x1214 like the other plates instead of 787x1198, the arc redrawn, the Explorer line one row lower) |
| 0.3 | the "0.3 Test" package (with a patched `desksrv.dll`, `Microsoft.Windows.WCPClient.dll`, `System.Windows.Explorer.dll`, `DesktopAurora.exe`, `setup.cmd`) | `cd6f61a1aae1d838`, 7,073,936 bytes | two more: LGFRAMEEXPLORER and LGFRAMEMAXEXPLORER get a band 3 rows shorter (the header lines at rows 76/77, not 79/80) and the Explorer body as translucent as the normal plate's |

Under 0.2 and 0.3 the normal frames, the caption buttons and `aerovision`'s buttons are pixel for pixel those of pre-0.1; the
Explorer headers and maximised frames differ, and with 0.3 the Explorer header's lines no longer fall where `realaero`'s
`explorer_rows` / `max_explorer_rows` put them (fitted to rows 78/79): until the frame set is fitted to it, pre-0.1 or 0.2
give the better Explorer header. The packages' `desksrv.dll` (4074's DWM) also holds a built-in frame set (PNGSTREAM 111-136),
but 4074 draws a style's own CompositedWindow streams and uses the built-ins only as a fallback (after the DWM is restarted):
0.2's built-ins are its style's streams again, 0.3's are 4074's stock Jade ones, so lhde reads the style and imports no
desksrv.dll. Nor does the desktop aurora come from the 0.3 package's `Microsoft.Windows.WCPClient.dll`: the aurora recipe reads
a source's `resources/<build>/` (`lhde-import --iso`), and `lhde-import --dir` takes Windows directories, not a theme package.

**TWIWMTB Aero** is older and simpler. Its `Explorer Glass.txt`: "This is the jade theme with some resources in the STREAM
folder modified. -BOFH" (and, for 4074 itself, a `MILExplorer` DWORD of 1 under `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer`
and the DWM turned on). Measured against 4074's `jade.msstyles` (`ut-dump --extract-streams`, 496 streams each), exactly six
streams differ, all CompositedWindow plates: LGFRAME, LGFRAMEEXPLORER, LGFRAMEMAX, LGFRAMEMAXEXPLORER, SMFRAME and BORDERONLY.
In Jade these six are one picture (801x1214, flat green 112,144,112 at alpha 213); in TWIWMTB's they are one picture again, of
the same size and layout: grey glass, the caption a gradient from grey 128 to 88 at alpha 102 (40 %), the borders a little
more opaque, the client area clear (alpha 0; in the Explorer plate from row 78). There is no caption-button pill in the plate,
and the buttons, overlays, shadows, caption fog and default icon are Jade's. None of its streams is in RealAero: no
CompositedWindow stream of pre-0.1, 0.2 or 0.3 is byte- or pixel-equal to one of TWIWMTB's six plates (the streams the three
share are Jade's own art), so what RealAero took from "TWIWMTB's Aero" is not this file's frames.
```
lhde-import --style Aero.msstyles             # recognised: local/themes/twiwmtb-aero.msstyles, the frame set twiwmtb-aero
lhde-theme explain twiwmtb-aero               # a bare style (no theme file): glass frames, build 4074
```

**Any other patch**, or any style with 4074's CompositedWindow class dropped in under a name of its own (`--style FILE NAME`,
`--styles DIR`), gets a frame set of that name in `generated/frames/NAME/` from its own streams (the recipe
`composited NAME realaero`, made again by `--regenerate`). The streams are the style's own, the geometry is not: its
`theme.ini` is `realaero`'s, with `msstyles` naming the style (and, when the style's maximised plates have the normal plate's
layout, as Jade's and TWIWMTB's do, the normal and Explorer plates' insets and rows for the maximised ones); the `theme.ini`
header and the manifest's `geometry` say so. A bare style then resolves with `Glass.frames = NAME` (THEME-FORMAT.md section 5)
and `Theme.build = 4074`. Only `realaero` has the shipped, fitted set and `aerovision`.

A tree imported before lhde called the style `realaero` holds `local/themes/aero-patch.msstyles` and the frame set
`generated/frames/aero-patch`: every import renames the file (`lhde-import --reindex` does only that), and
`lhde-import --regenerate` also makes the frame sets again under the new name. `aero-patch` stays an alias of `aero4074`, so a
`settings.ini` that selected it keeps working, and a theme file that still says `style = aero-patch` gets `realaero` (the
resolver's fallback: "style aero-patch not imported: realaero"); `frames = aero-patch` in a theme file of your own needs the new
name.

### Icon packs
An icon recipe (`share/icons/NAME.theme`, chosen by a theme's `Desktop.icons`) maps flxp's icon keys to sources: `pe:FILE#ID`
(an icon in an imported DLL) or `file:PACK/PATH` (a file of an icon pack imported with `lhde-import --icons`). A pack is any
directory of PNGs and `.ico` files under a free licence; `lhde-import --icons DIR NAME [--licence FILE]` writes it into the
Windows tree's `local/icons/NAME/` (relative paths kept; every PNG becomes a `.ico` with 16, 24, 32, 48, 64, 128 and 256 px
images, downscaled once there instead of at every start; `.ico` files are copied; the licence and readme beside it and
`source.ini` go with it) and indexes it as `icons/NAME`. A pack recipe says `requires = icons/NAME` (without the pack the
resolver falls back like a recipe whose resources are missing) and `fallback = RECIPE...`: the first of those whose files are
there gives every key the pack has no picture for, any file not imported, and the toolbar strips.
The one shipped: `xp-hires`, the CC0 "Windows XP High Resolution Icon Pack" by marchmountain (1024 px PNGs redrawn after
XP's icons; release 02 from github.com/marchmountain/-Windows-XP-High-Resolution-Icon-Pack, 159 MB zip; its folder
`Windows XP Icons`, 500 pictures named by what they show), mapped key by key to xp.theme's ids (pdf and settings have no
picture: XP's, 2000's or ReactOS's stand in):
```
lhde-import --icons "Windows XP High Resolution Icon Pack/Windows XP Icons" xp-hires --licence LICENSE   # 15 s, 36 MB
lhde-theme layer-set Desktop.icons xp-hires                                                              # or a theme file's [Desktop] icons
```
The 16 px images are the 1024 px pictures scaled down: softer than XP's hand-drawn 16 px icons; at 32 px and up they are
sharper.

### Window icons
A window without an icon of its own gets one from the class map (docs/THEME-FORMAT.md section 9): terminals (urxvt, xterm,
st, alacritty, kitty, foot, `*terminal*`, ...) cmd.exe's, Display Properties desk.cpl's Display icon, luxpad notepad.exe's;
then its desktop file's `Icon=`, then the generic application icon. The same answer is in the caption, the Alt+Tab switcher,
the task buttons and the Open With list. Your own patterns go first in `~/.config/lhde/icons/apps.ini`:
```
[classes]
mpv = video
my-terminal* = cmd
```
cmd.exe, desk.cpl and notepad.exe are part of the xp, 2k, 4074 and reactos imports; a Windows tree imported before they were
gets them by importing those media again (files already there are kept): `lhde-import --iso` of the same ISOs, or
`lhde-import --pack` of a pack made again with `lhde-pack`. `lhde-theme icon urxvt` says what a window of a class gets and
where it comes from.

### The Start button's flag
The classic taskbar's Start button and the Explorer's brand band show the imported Windows flag. Another picture takes its
place with settings.ini `[taskbar] start_icon` (Display Properties > Shell > Start icon) or a theme's `Shell.start_icon`:
`windows` (the flag, the default), `windows:2k` or `windows:xp` (Windows 2000's or XP's own flag under any theme, when
that build is imported: the menu lists "Windows 2000 flag", "Windows XP flag"), `windows:4051` or `windows:4074` (the
Longhorn builds' white flag, from their shell branding DLL shellbrd.dll: "Longhorn 4051 flag", "Longhorn 4074 flag"; a 4074
tree without shellbrd.dll shows Jade's flag of the same design instead), a build that is not there gives the theme's flag, `lhde` (lhde's own mark, two overlapping windows), `linux` (a penguin), `freebsd` (a red
daemon's face), `auto` (the penguin on Linux, the daemon on FreeBSD, lhde's mark elsewhere), or a picture of your own as a
path (`~/pictures/start.png`, an `.ico`), `file:PACK/PATH` (an imported icon pack) or an icon key (`computer`). It is drawn at
the flag's size, 16 px on the classic button, 20 px under a visual style. The three drawings are lhde's own
(`share/icons/flags`, made by `tools/start_icons.py`); the Avalon Start buttons of luxshell's packs are bitmaps and keep their
flag. docs/THEME-FORMAT.md section 2b. shellbrd.dll is part of the 4051 and 4074 imports; a Windows tree imported before it
was gets it by importing those media again (files already there are kept).

The terminal every part of the desktop starts (Super+Return, Open Terminal Here, Quick Launch's Command Prompt, a
`Terminal=true` program) is settings.ini `[commands] terminal` (docs/SETTINGS.md "The terminal"), by default the first of `cmd`,
`urxvt`, `xterm`, `x-terminal-emulator` on PATH: a script `cmd` of your own that starts a terminal looking like cmd.exe is
taken first. It runs in the folder it is opened for; for `Terminal=true` programs it gets `-e PROGRAM ARGS...`, so such a script
passes its arguments on (`exec urxvt -bg '#000000' ... "$@"`).

## lhde-theme
The resolver from the shell (docs/THEME-FORMAT.md, liblhde):
```
lhde-theme list                         every theme: the user's, the shipped ones, bare styles; "style missing" marks a theme
                                        whose visual style is not imported (the settings lists leave it out)
lhde-theme resolve aero5048 --why       the record, each key with where it came from (file, base, current, default, fallback + reason)
lhde-theme resolve luna --get path.style     one key; --files: the theme files only (no current layer); --shell: as shell variables
lhde-theme current                      the selected theme's name (settings.ini [theme] name)
lhde-theme set jade4074                 settings.ini [theme] name (the current layer dropped), then _LH_THEME on $DISPLAY
lhde-theme layer                        the current layer: settings.ini [current], the unsaved changes on top of the theme
lhde-theme layer-set Glass.composition 0   a key of the selected theme's layer ("-" removes it); layer-clear drops the layer
lhde-theme save-as my-jade "My Jade"    the theme with its layer as ~/.config/lhde/themes/my-jade.theme, selected
lhde-theme delete my-jade               one of your theme files
lhde-theme styles | schemes             the visual styles and the classic schemes Display Properties lists
lhde-theme set-key aero4074 Glass.composition 0    -> aero4074-modified.theme (the flyout writes the current layer instead)
lhde-theme setting sidebar width 200    a per-user key; without VALUE: print it
lhde-theme style jade4074               what liblhde reads from a style (kind, format, build, family, first scheme)
lhde-theme explain [THEME]              where every visible part comes from ("When something looks wrong" above); --files THEME
lhde-theme dirs [--list|--windows|--user]   the three trees and the search order; --list for scripts
lhde-theme find REL | find KIND NAME    one data file (exit 1 when no tree has it); lhde-theme path VALUE: a theme value as a path
lhde-theme icon urxvt [INSTANCE]        the icon a window of that WM_CLASS gets (class map, desktop file, generic) and from where;
                                        --key KEY [--set ICONS]: one icon key's image; --desktop ID, --size N
```

## Themes and switching them

One setting for everything (docs/SHELL-DESIGN.md 14): the root property `_LH_THEME` holds a theme *name* (a theme file, an
alias or a bare style; docs/THEME-FORMAT.md), its resolved record is `_LH_THEME_RESOLVED`. luxwm picks its frames from it,
luxshell its taskbar/sidebar pack, flxp-desktop the wallpaper, and clients (extendframe, flxp) their visual style and glass; all
of them follow a change live, nothing restarts. The choice is kept in `~/.config/lhde/settings.ini` (`[theme] name`) and
published when a session starts without one. The theme files are `share/themes/NAME.theme` (shipped, installed as
`$PREFIX/share/lhde/themes/`) and `~/.config/lhde/themes/NAME.theme` (yours: "Settings and your themes" below); any visual style
in the Windows tree is also a bare theme (an XP style imported with `lhde-import --style`, e.g. Royale, Zune, Embedded).

| Name (aliases, from the file's `[Theme] aliases`) | Frames: glass / classic | Taskbar, pack | Compositor |
| --- | --- | --- | --- |
| `aero4074` (`realaero`, `aero-patch`, `aero`) | Aero glass (`realaero`, Lucas Brooks' RealAero style) / `jade4074-classic` | Avalon, `4074-aero` | auto: glass with picom, Jade classic frames without |
| `aerovision` | Aero vision glass (`aerovision`) / `jade4074-classic`; the luxnav "vision" header | Avalon, `4074-aerovision` (glowing taskbar text) | auto |
| `jade4074` (`jade`, `jade4074-classic`) | - / Jade msstyles frames (`jade4074-classic`) | Avalon, `4074-aero` | off |
| `slate4074` (`slate4074-classic`) | - / Slate 4074 msstyles frames | Avalon, `4074-slate` (30 px bar, nearest-neighbour scaling) | off |
| `slate4051` (`slate4051-classic`) | - / Slate 4051 msstyles frames | Avalon, `4051-slate` (29 px bar, bilinear scaling, 4051 images, clock tile in the list) | off |
| `plex4042` | - / the Plex style's own | Avalon, `4042-plex`; XP Explorer chrome | off |
| `basic5048`, `aero5048` | 5048's uDWM bitmaps (`aero5048`) / the style's own | classic | off (basic) / on (aero, `base = basic5048`) |
| `basic5112`, `aero5112` | 5112's DWMWindow streams (`aero5112`) / the style's own | classic (pack `5112-aero` for `Shell.taskbar = avalon`) | off / on |
| `luna` (`luna-blue`, `luna4051`, `luna-xp`), `luna-olive`, `luna-silver` | - / Luna msstyles frames from 4051's copy (`luna4051-blue`, `-olive`, `-silver`); style XP's own Luna | classic (flxp-taskbar in Luna's look) | off |
| `lunar`, `modern`, `mizu`, `lautus` | ReactOS's free styles, drawn live from the style | classic, in the style's look | off |
| `classic` (`windows-classic-standard`) | Windows Classic from the scheme (`windows-standard`) | classic | off |

**Wallpapers.** The wallpaper is the theme key `Desktop.wallpaper` (with `Desktop.mode`, `Desktop.color`), a relative name
`wallpapers/GROUP/NAME` resolved through the Windows tree (`index/wallpapers/<source>`, `local/wallpapers/`): the 4074 themes
get 4074's Bliss (the green leaves), slate4051 4051's (the wheat field), plex4042 4042 main's, aero4074 and aerovision a demo
image of the workspace (`lhde-import --from-workspace`; without it the build's Bliss), basic/aero5048 5048's glass facade,
basic/aero5112 5112's grass blades, luna XP's Bliss, luna-olive and luna-silver XP stock pictures, the ReactOS themes Pexels photos
chosen by aap (the free source: `free/timmossholder-9398211` and three more; filled, cropped to the screen rather than
stretched as XP's Stretch would).
Your own choice wins: Display Properties' Desktop tab and Set as Desktop Background write it into the current layer
(`settings.ini [current]`), your own theme file's `[Desktop] wallpaper`, or `settings.ini [desktop] wallpaper = none` for no
picture in any theme (docs/THEME-FORMAT.md section 3).

**4051 vs 4074 Slate.** Builds after ~4060 look like 4074: their Avalon bars scale images nearest-neighbour, so the start
button (imageres 1156, 74x23, drawn 79x29) has the blocky flag; 4051 scaled bilinear (the smooth flag). `slate4051` has its own
pack for that and for 4051's other differences: a 29 px bar, the images of 4051's own imageres.dll (the right-angled tile
arrows), the clock as a tile in the list with the 96 px face, no power tile. 4051 really ran the classic Win32 taskbar there; the
Avalon taskbar with the 4051 start button stands in for it (`share/packs/4051-slate/shell.lua`).

**Fonts.** Each theme names its font directory (`Fonts.fonts`, default the theme's build: `fonts/<build>` in the Windows tree,
then fontconfig; docs/THEME-FORMAT.md); luxwm, luxshell and flxp load it while the theme is active, so captions, taskbar and menus
use the Segoe UI that 4074 ships (`fonts/4074/seguibk.ttf`, version 0.7) instead of a fallback. Nothing is installed system-wide.
`LHWM_DEBUG=1` (luxwm) and `LHSHELL_DEBUG=1` (luxshell) log the face the caption / pack font resolves to. luxshell draws its text
with wuxtheme's GDI text, the glyphs flxp and luxnav draw (whole-pixel stems instead of pango's fractional positions). In Aero
vision the task buttons' text is black on a white halo (pack `4074-aerovision`, `taskbar_text`).

**Font linking (wux).** A character the text's face lacks is drawn, and measured, with a face that has it, as Windows' font
linking does (the registry's FontLink\SystemLink, then Uniscribe's fallback): first the faces `share/fonts/fontlink.ini` links
to the family (`[SystemLink]`, `Tahoma = MS UI Gothic, Gulim, SimSun, PMingLiU`, XP's own lines; a copy in
`~/.config/lhde/fonts/fontlink.ini` is read instead), then fontconfig's faces for the family that have the character (the
theme's fonts, the imported ones, ReactOS's, the system's: Noto, DejaVu, Unifont, an emoji font). The linked face is taken at
the font's height, weight and style and drawn on its baseline, clipped to its ascent and descent, so a line keeps its height;
the face's own glyphs do not change. The missing glyph (a box) remains only when no installed face has the character. With XP's
East Asian faces among the fonts (msgothic.ttc, gulim.ttc, simsun.ttc, mingliu.ttc) Japanese, Korean and Chinese look as on
an XP with East Asian support (their hand-tuned bitmaps at 8 and 9 pt); without them fontconfig's CJK face (or Unifont) draws
them. Emoji are monochrome, in the text colour, as GDI draws them: colour-only faces
(Noto Color Emoji's bitmaps) are passed over for an outline face (Noto Emoji, DejaVu Sans, Symbola, ReactOS's Verdana). Symbol
fonts (Marlett, Wingdings) are never linked; a default-ignorable character the face lacks (a variation selector, a zero-width
joiner) draws nothing. luxshell's and luxnav's text (wuxtheme's GDI) takes fontconfig's faces, and the link table when the
program loads it (`ut_load_font_links`); luxwm's captions are pango's, which has its own fallback.

**Dialog fonts (wux).** "MS Shell Dlg" and "MS Shell Dlg 2", the face of dialog templates and of `DEFAULT_GUI_FONT`, stand for
Tahoma under every style, as XP's and 4074's FontSubstitutes have it: 4074's Display Properties under Jade is Tahoma 8 (its OK
button 73x21). A 4074 dialog shown in Segoe UI (its About box) names the face in its template; so does ours. The Explorer's Filter
box is in the pane's own font (the icon title font: Segoe UI 9 under Jade, as 4074's).

**Keyboard cues (wux).** As in XP, mnemonics are not underlined until the keyboard is used (Display Properties > Appearance >
Effects..., "Hide underlined letters for keyboard navigation until I press the Alt key", `[effects] keyboard_cues`): a popup menu
underlines them when it was opened from the keyboard (the last input was a key press: Alt+V, Shift+F10, the menu key), the
Explorer's menu band while Alt is held and while it is in keyboard mode or has a menu open from it, and pressing Alt shows them
in the window for good (XP's UI state: WM_CHANGEUISTATE / WM_UPDATEUISTATE / WM_QUERYUISTATE; the rebar's "Address" label
follows it).

**Menus and clicks.** As in Windows, a click outside an open menu closes it and then does what it would have done without the
menu: the window under the pointer is activated and gets the click. A right click on another file, another program's window or
the desktop with a context menu open closes that menu and opens the new place's own; a left click on the list selects there; a
click on another caption, the taskbar or a tile acts on it. This holds for every menu: flxp's and the desktop's context menus and
menu bars, luxwm's window menu, luxshell's menus and flyouts, whichever program the click goes to. Only the start menu keeps a
click on the taskbar (XP's start menu belongs to the taskbar): a click on the Start button while it is open closes it without
opening it again, a click on a task button closes it without switching; a click on the desktop or a window closes it and acts
there. The sources (Wine's and ReactOS's menu loop, Microsoft's documentation) and how it is done over X: docs/CLIENT-PROTOCOL.md
"Menus and clicks". Any mouse button activates a window (left, middle or right), as in Windows.

**Window icons.** Captions, the Alt+Tab switcher and task buttons show the window's `_NET_WM_ICON` (the size nearest at or above
16 px), else what the class map or its desktop file gives ("Window icons" under "Getting the Windows resources": terminals get
cmd.exe's), else its `WM_HINTS` icon pixmap (xclock, Xt/Motif/FOX programs), else the generic application icon, else the theme's
default icon: on the glass themes the Windows flag (`DEFAULTICON` of the msstyles), on the classic and Luna themes the XP
application icon. A window that changes its icon is redrawn at once.

**Switching.**

| Where | Start with a theme | Switch while running |
| --- | --- | --- |
| a session | `lhde-session start slate4074` (no name: the last one, else aero4074) | `lhde-session theme jade4074` from any terminal |
| the lab | `LAB_THEME=jade4074 session/lab.sh start` | `session/lab.sh theme slate4074` (or `LAB_THEME=slate4074 session/lab.sh restart-wm`) |
| anywhere | | `lhde-theme set slate4074`, or `xprop -root -f _LH_THEME 8u -set _LH_THEME slate4074` |

`luxwm -t NAME` / `LHWM_THEME=NAME` only applies while the display has no `_LH_THEME` yet; after that the root property wins
(a restarted luxwm keeps the session's theme). `LHSHELL_THEME=PACK` (a pack name or directory) is only luxshell's fallback when
no theme is known. A name that is not a theme is ignored (the current theme stays; luxwm and luxshell log it).

## The session (lhde-session)

`lhde-session start [--nested | --attach] [THEME]` starts, in this order: the root wallpaper once, luxwm in a restart loop,
picom when the theme wants a compositor, a terminal, flxp-desktop and luxshell (docs/ARCHITECTURE.md "A running session"). The session's programs get
`XDG_CURRENT_DESKTOP=lhde` and `DESKTOP_SESSION=lhde`, so lhde's default programs apply ("File types and programs").
Without a flag it is a real X server on `$LHDE_DISPLAY` (default `:1`) and `$LHDE_VT` (default vt8), started with startx from a
console login, with `~/.xprofile` (the user's X setup: keyboard map, pointer devices) sourced first, as a display manager does
before its sessions; `--nested` a Xephyr window (`LHDE_GEOMETRY=WxH`, default 1280x800) on the current display, the session inside it on
`$LHDE_DISPLAY` or the first free display from `:2`; `--attach` the session's programs on an X server that already runs on
`$LHDE_DISPLAY` (else `$DISPLAY`). `lhde-session xsession [THEME]` is the session a display manager runs (the X session entry
`$PREFIX/share/xsessions/lhde.desktop`): the same programs in the foreground on the display manager's `$DISPLAY`, with a session
bus of its own when the login has none and no terminal unless `LHDE_TERMINAL` names one (in `~/.xprofile`, which LightDM's
session wrapper reads); it returns when the session ends (Log Off, `lhde-session stop`), and the display manager ends the
server and shows its greeter again. Every program of a session has `LHDE_DISPLAY` set to its display. The control commands act on
`$LHDE_DISPLAY`, else the one running session, else `$DISPLAY`:

```
lhde-session theme NAME                              switch the theme (root _LH_THEME; nothing restarts)
lhde-session taskbar avalon|classic|classic+sidebar|none   the bottom bar, live ("Classic taskbar instead of the Avalon one")
lhde-session shell on|off                            start / stop luxshell (the Avalon taskbar and sidebar)
lhde-session picom on|off                            start / stop picom (glx; LHDE_PICOM_BACKEND=xrender for Xvfb)
lhde-session desktop on|off                          start / stop flxp-desktop; restarts luxshell without / with its desktop layer
lhde-session stop                                    end the session: luxshell, flxp-desktop, luxwm, picom, the session bus and
                                                     every process on it, and the X server of start and --nested; under
                                                     --attach, --nested and xsession every process the session started (its
                                                     LHDE_SESSION_TAG), a terminal or an autolaunched sound server too
```
Environment: `LHDE_PICOM=0|1` forces the compositor off / on for the session, luxshell included; `LHDE_SHELL=0` without luxshell;
`LHDE_DESKTOP=0` without flxp-desktop (luxshell then shows its own desktop layer); `LHDE_WM=fvwm` an fvwm2 session (`lab.fvwm2rc`);
`LHDE_TERMINAL=COMMAND` (default the terminal of settings.ini `[commands] terminal`; `none` for no terminal); `LHDE_WINDOWS` another Windows tree. State and logs:
`$XDG_RUNTIME_DIR/lhde-session<DISPLAY>/` (`theme`, `shell`, `desktop`, `luxwm.log`, `luxshell.log`, `flxp-desktop.log`,
`picom.log`, `session.log`). A real session or an xsession without a D-Bus session bus gets one of its own, stopped with the session.

**flxp-desktop** shows the wallpaper and the icons in a `_NET_WM_WINDOW_TYPE_DESKTOP` window, started after luxwm and with
luxshell, from the session shell (so it and the explorers it opens share DISPLAY, the session D-Bus and PATH). It takes the
wallpaper and the icon set from the session theme's record (`Desktop.wallpaper`, `Desktop.mode`, `Desktop.icons`) like everyone
else; `--wallpaper FILE` (`FLXP_WALLPAPER`) overrides it for one run (as an exported `FLXP_<KEY>` would a flxp.ini key, which
is why the session exports none). It survives theme switches (it is not part of the WM loop). While it runs luxshell is started with
`LHSHELL_DESKTOP=0` (no desktop layer of its own: flxp-desktop fades to black in maximised mode itself); `LHSHELL_DESKTOP=0` works
for any luxshell start.

**Startup wallpaper.** `lhde-session` sets the root background once, before anything else paints, with `lhwall.sh` (sourced here
and by `lhde-session desktop on|off`): the session theme's resolved `Desktop.wallpaper` and `Desktop.mode` (the current layer, the
theme file and its base chain, the build's default; `settings.ini [desktop] wallpaper = none` applied), mapped to `feh
--bg-fill|max|center|tile|scale`; `none` is a plain root (`xsetroot -solid '#3a6ea5'`); `LHSHELL_WALLPAPER=0` forces `none`.
luxshell never runs feh/xsetroot while another program owns the desktop (`LHSHELL_DESKTOP=0`, i.e. flxp-desktop on, or a
`_NET_WM_WINDOW_TYPE_DESKTOP` window of another client), so the session shows one wallpaper from the first frame on.

**Session commands** (luxshell, docs/SHELL-DESIGN.md 14): `logoff`, `standby`, `shutdown`, `restart`, `lock`, overridable in
`~/.config/lhde/settings.ini` under `[commands]` (`name = shell command`). Defaults: `logoff` = `lhde-session stop` when an
lhde-session runs on the display, else `luxwmc quit` (luxwm exits cleanly: its root properties are deleted, the windows stay
mapped; the lab's `restart-wm` brings it back); `standby` = `zzz` if installed, else `loginctl suspend`; `shutdown` = `loginctl
poweroff`; `restart` = `loginctl reboot`; `lock` = `xlock` or `slock` if installed. From a terminal:
`xprop -root -f _LHSHELL_COMMAND 8u -set _LHSHELL_COMMAND logoff`. flxp's start panel asks first, then runs the same
`[commands] logoff` (else `lhde-session stop` when an lhde-session runs on the display, else it ends luxwm with `luxwmc quit`)
and `[commands] shutdown` (default `loginctl poweroff`). Under a display manager Log Off is the end of the login: the session
ends and the greeter comes back.

## Measuring the desktop (lhde-measure)

`lhde-measure` samples a running session's processes and prints what they cost; run it from a terminal of the session (or
with `--display :N`):

```
lhde-measure [--display :N] [--seconds 60] [--interval 1] [--warmup S] [--workload none | aurora WxH]
             [--fps 30] [--threads 1] [--sprites] [--json FILE]
```

It finds luxwm, luxshell, flxp-desktop, flxp-taskbar, flxp-startmenu, every flxp, mupf, luxfind and picom by the `DISPLAY`
in their environment, the X server by its command line; every other process with that `DISPLAY` is one row outside the
session's total. Per row: CPU (% of one core), resident memory, wakeups a second (the times its threads were scheduled in)
and GPU % (the engine time of its DRM clients from `/proc/PID/fdinfo`: i915, xe, amdgpu, Linux 5.19 and later, readable for
your own processes only; `-` is no GPU client, as under software GL or picom's xrender backend, `?` an unreadable one, such
as an X server run as root). Below the table: picom's share of the session's CPU; the repaints a second, counted by an
XDamage listener on picom's overlay window (with `use-damage = false`, session/picom-glass.conf, each is a full-screen
recomposite), with picom's and the X server's CPU per repaint; the GPU as a whole where that is readable without root
(`gpu_busy_percent` on AMD, `intel_gpu_top -J` when it may read the PMU: CAP_PERFMON or `kernel.perf_event_paranoid` ≤ 0);
the power: the battery's discharge rate through `lhde-hw -k battery` (only on battery: on AC the line says so), and the CPU
package's RAPL energy when `/sys/class/powercap` is readable.

`--workload aurora WxH` runs `build/examples/aurorademo` (the preview-pane aurora; not installed, looked for beside the
tool's build tree, then on `$PATH`) at that size over the desktop for the warm-up (default 3 s) and the measured time, one
thread at `--fps` (`--sprites` its sprite player), and adds the demo's own frame rate and frame time. On FreeBSD CPU, memory
and context switches come from `ps` and `procstat`; there is no GPU column.

## Keys in the session

Default keys, override in `~/.config/lhde/keys` (one binding per line; docs/LUXWM.md). docs/KEYS.md lists every shortcut,
the programs' fixed ones too, and which Super combinations are free.

| Keys | Action |
| --- | --- |
| Super (pressed and released alone) | start menu (luxwm sends `_LHSHELL_START`; again closes it; `Super_L none` in the keys file turns it off) |
| Super+Return | terminal (urxvt), Super+t for xterm |
| Super+e | flxp Explorer (ROX-Filer when flxp is not installed) |
| Super+d | show desktop, as Windows' Win+D: minimises the visible windows (they stay minimised); Super+d again brings exactly those back, but only if nothing changed in between (no window restored, activated, opened or closed); otherwise it is a new "show desktop" |
| Super+r | Run: the start menu's Run dialog, as Start > Run... (`_LHSHELL_COMMAND run`, which luxshell hands to the start menu); settings.ini `[commands] run` runs something else instead (dmenu, rofi), as does `Mod4+r exec ...` in your keys file |
| Super+Shift+S, Super+Shift+F, Super+Shift+W | a screenshot of a rectangle dragged with the mouse (Windows 10's snip key), of the full screen, of the active window with its frame (luxshot, "Screenshots" below; `_LHSHELL_COMMAND screenshot_region`, `screenshot`, `screenshot_window`, settings.ini `[commands]` of those names to run something else). Print is not bound, it may be your compose key: `Print shell screenshot` in the keys file binds it (`Mod1+Print shell screenshot_window`, `Shift+Print shell screenshot_region` likewise) |
| Super+s | sidebar under the windows (part of the desktop) ⇄ on top of them, at once (`_LHSHELL_COMMAND sidebar-stacking toggle`; saved as `[sidebar] stacking`) |
| Super+h | hide the sidebar ⇄ show it: minimized into the taskbar and back to the mode it had, at once, as the taskbar's round toggle button (`_LHSHELL_COMMAND sidebar-mode toggle`; saved as `[sidebar] mode`) |
| Super+q or Alt+F4 | close window |
| Alt+Space | the window menu (Restore, Move, Size, Minimize, Maximize, Close; arrows, mnemonics, Enter, Esc); also a right click on the caption or a click on the caption icon (double click there: close) |
| Alt+Space, M / S | keyboard move / size: arrows move (size: the first arrow picks the edge) in half-button steps, Ctrl+arrow 1 px, the mouse takes over, Enter or a click accepts, Esc puts the window back |
| Alt+Tab, Super+Tab (Shift: backwards) | XP's task switcher: while Alt (Super) is held each Tab selects the next window in it (the arrow keys move in its grid), nothing is restacked meanwhile; releasing Alt, Enter or a click activates the chosen one, every other window keeps its stacking order; Esc cancels |
| Super+Up / Super+Down | maximise / minimise |
| Super+1..4 | workspaces (virtual desktops: the taskbars show the current one's windows; `_LHSHELL_COMMAND desktop N\|next\|prev` or any pager's `_NET_CURRENT_DESKTOP` request switches too; pressed while moving a window, the window goes along; the window menu's Move to Desktop moves one too) |
| drag caption | move; drag edges and corners: resize |
| double-click caption | maximise/restore |
| Super+drag | move the window from anywhere on it (berry's default; berry's Alt+drag resize is off, Alt+clicks go to the program: Alt+Space, S sizes with the mouse) |

`luxwmc` (in `build/bin`) has berry's IPC commands (e.g. `luxwmc window_close`, `luxwmc switch_workspace 1`, `luxwmc quit`,
`luxwmc reload-theme`). Minimised windows are only hidden until the taskbar exists, and Alt+Tab reaches hidden windows.

## luxwm: animations and dragging

The animation set is the theme key `Glass.animations` (`4074plus`, `4074`, `5048`, `invented`, `none`; Display Properties'
Appearance tab), `LHWM_ANIMATIONS=NAME` overrides it for one luxwm run, and `ANIMATE_STYLE` in `luxwm/config.h` is the default
(`ANIM_4074PLUS`). With picom: `4074` fades a window in over 350 ms with a slight scale-in when it opens or is restored (standing
in for 4074's 3D swing), while minimise, close and maximise/restore are instant, as in 4074; `4074plus` adds a gentle centre zoom
on open, a grow on restore and a shrink on minimise; `5048` is the April 2005 uDWM curve (266 ms); `invented` luxwm's own,
non-Longhorn 250 ms shrink towards the bottom edge plus a maximise morph. Without a compositor luxwm flies the caption bar to the
taskbar button like XP on minimise, restore and maximise (`ANIMATE_WIREFRAME true` for XOR zoom rectangles instead). `none`, or
`ANIMATE false` in `config.h` and `make`, turns all of it off (luxwm then sets no `_LHWM_ANIMATE`, so the picom rules match
nothing). `DRAG_INTERVAL` (ms, default 16) caps how often an interactive move/resize is applied; `DRAG_THRESHOLD` (px, default 4,
Windows' SM_CXDRAG) is how far the pointer must move before a caption press becomes a move, so a double-click with a shaky hand
restores a maximised window instead of dragging it.

## Extended glass frames and the navigation bar (examples)

**Extended frames** (docs/CLIENT-PROTOCOL.md): `make && DISPLAY=:2 build/examples/extendframe` opens the reference client
(an Explorer-style 60 px glass header; drag it, double-click to maximise, drag the right edge, Escape or q quits). Without glass
(Slate, Luna, Jade, no picom) its header shows luxwm's `_LHWM_HEADER_PIXMAP`, the theme's caption band continued down. Under a
glass frame set (aero4074, aerovision, aero5048, aero5112) the glass header is the set's Explorer plate (`plate_explorer` in
`share/frames/*/theme.ini`); `glass_alpha` there sets how see-through the frame glass is (0.5 matches 4074's screenshots, 1.0 is
the texture as stored), `glass_alpha_mode = square` the alternative 2005 weighting. `extendframe -c` also takes the caption rows
(experimental `CLIENT_CAPTION`: it draws its own title there, luxwm's caption buttons stay clickable through a hole in its input
shape).

**The navigation bar of the concept art** (docs/NAVBAR.md, `luxnav/`): switch to Aero vision (`session/lab.sh theme
aerovision`, or `xprop -root -f _LH_THEME 8u -set _LH_THEME aerovision`) and run `build/examples/navdemo [-r ROOT] [DIRECTORY]`:
a small file browser with the title in the frame's 15 px deco, the back/forward orb, the breadcrumb (click a segment; click the
box's empty part or Ctrl+L to type a path, Enter goes, Escape cancels; "«" stands for the segments that do not fit), a search box
that filters the listing (Ctrl+F, or just type), back/forward (also Alt+Left/Right, mouse buttons 8/9; Backspace goes up),
double-click a folder line to open it; drag the header to move, double-click it to maximise, the top 3 rows resize. Escape
(outside a field) or Ctrl+Q quits. `-r ROOT` starts the breadcrumb at ROOT instead of "File System" (`/`); `NAVDEMO_DEBUG=1` prints
luxnav's layout. It works under every theme (glass or luxwm's header pixmap); the vision geometry needs `aerovision`. Tuning:
navdemo reads the frame set's `nav.ini` (`share/frames/aerovision/nav.ini`), else the theme's navbar layout
(`share/navbar/vision.ini`, which flxp's Explorer reads); orb size, boxes, fonts, colours, the text glow (comments there); live
with `session/theme-reload.sh` or `session/theme-watch.sh`. Installed, copy the file to `~/.config/lhde/<same path>` to edit it.

Experimenting with the header (docs/NAVBAR.md "Presets"): run `session/theme-watch.sh :2` in one terminal and
`NAVDEMO_DEBUG=1 DISPLAY=:2 build/examples/navdemo` in another, then edit the nav.ini and save: every save reloads the header.
The file is a set of presets (`[preset small]`, `[preset big]`, `[preset concept]`, each with all keys; `preset = NAME` at the top
picks the default); in navdemo `p` / `P` cycle through them live (the title shows `[NAME]`, `NAVDEMO_PRESET=NAME` starts with one)
and a new size is a copied and renamed section. To move the breadcrumb box or the search box, set `address_dy` / `search_dy`
(rows, + = down) or `address_dx` / `search_dx` at the top of the preset; `orb_*`, `address_*`, `search_*` `_x`/`_y`/`_w`/`_h`,
`title_dx`, `title_baseline` and `crumb_text_dx`/`_dy` place things absolutely (x in client pixels, y in frame rows; empty =
automatic, whose value the comment beside each key gives). The numbers to start from: NAVDEMO_DEBUG prints every part's final
rect (client x, y, the frame row, size) on each relayout. `variant = big` is the tall header with the travel buttons' drop-down
arrows (69 rows); there a press on an arrow, or a right click on back/forward in either variant, opens the history list.

The right-hand toolbar and the drop-downs (docs/NAVBAR.md "Toolbar", "Breadcrumb drop-downs"): nav.ini's `tools` key lists the
items per preset (`tools = search_field`, the small and big presets, is the search box alone; `[preset concept]` has `tools =
search favorites`, the concept's magnifier and star orb; all kinds are commented at the top of nav.ini: `search`, `search_field`,
`favorites`, `bookmark:PATH[:LABEL]`, `views`, `newfolder`, `separator`). `NAVDEMO_TOOLS="newfolder views separator search
favorites"` overrides the list for a run. In navdemo: the magnifier brings the search field out (it goes back when it loses the
focus empty); the star opens the GTK bookmarks (`$XDG_CONFIG_HOME/gtk-3.0/bookmarks`) with "Add current folder" at the top (point
`XDG_CONFIG_HOME` at a scratch directory to try it without touching your own); a bookmark button goes to its folder; Views switches
the listing between List and Details; New Folder creates "New Folder", "New Folder (2)", ... A hovered item shows a tooltip after
half a second. Every chevron of the breadcrumb is a drop-down: a press lists that folder's subfolders (sorted, dot folders left
out, the next segment's folder bold and selected), the chevron after the last segment appears while the breadcrumb is hovered
(`sep_last`), and "«" lists the collapsed ancestors; Up/Down/Home/End or a letter move in a list, Enter or a click goes there,
Escape or a click outside closes it. The icons come from the theme's `path.resources` (its build's shell32.dll; nav.ini
`icon_dir` overrides it), the star from the visual style.

## The Explorer's look, also under another window manager (flxp)

Which Explorer a window gets is the theme's (`[theme] name` in settings.ini, or the session's `_LH_THEME`), under luxwm, under
another window manager such as fvwm, or none: its `Explorer.look` (xp, xpx), else its `Explorer.chrome` (xp, longhorn; auto =
longhorn while luxwm runs). One line in flxp.ini overrides it for every theme, `look = xp | xpx | longhorn` (empty or `theme`:
the theme decides; docs/SETTINGS.md).

The Longhorn header is part of luxwm's frame. Under another window manager it is drawn inside the window, under the other
window manager's caption (which shows the title): the 4051 and 4074 headers at their Small size, the vision header (aerovision,
5048, 5112 and themes based on them) without its title row and caption buttons, opaque on its own gradient; the places pane,
the task band and the Longhorn views are the same as in the session. flxp follows luxwm starting, stopping or crashing within a
few seconds (docs/CLIENT-PROTOCOL.md "Without luxwm").

So Slate 4051's Explorer under fvwm is one line in `~/.config/lhde/settings.ini`, or `lhde-theme set slate4051`:

```
[theme]
name = slate4051
```

and the XP-extended look under Luna (below) is `look = xpx` in `~/.config/lhde/flxp.ini` with `name = luna`.

## The XP-extended look (flxp)

`look = xpx` (flxp.ini) or a theme's `Explorer.look = xpx`: the XP Explorer with the Longhorn panes, for the XP-era styles
(Luna and its colours, classic, the community styles) and under any window manager. XP never had it; it is a vision look, and
where its parts are mixed the choice is taste (said where it is made in the code). What it is made of:

- **XP's chrome**: the frame (luxwm's or the other window manager's), the menu bar, the Standard Buttons toolbar, the Address
  bar, as the XP look has them; View > Toolbars as there.
- **The places pane** at the left, where XP has its task pane: the Longhorn look's pane (the Filter box, Common Places,
  Computer, Bookmarks, folding groups, the current folder in bold) in the colours of the task pane it replaces: the pane in the
  shellstyle's section colour (Luna's light blue, Olive's cream, Silver's grey; classic: the window colour), the group titles
  bold in its title colour, the names in its link colours, XP's Tahoma 8. View > Explorer Bar > Folders and Places still put
  the Folders tree or XP's places bar in its place.
- **The details pane** at the bottom, across the window, in place of the status bar (off in this look; View > Status Bar brings
  it, `statusbar_xpx`): the task band in the idiom of Vista 5048's details pane. Small (68 rows, 5048's: 66 under a two-row
  edge) it shows the item's 64 px icon or picture, its name in Tahoma 16 px with the type under it, and its properties as
  "Label : value" (Size, Date Modified, Dimensions for a picture, Description, Tags, ...) in up to three columns of three rows,
  then "Show all properties..." (the Properties sheet); nothing selected "N items" and the folder's own lines; several items "N
  items selected" and their shared values. The tasks (Make a new folder, Open, Rename, ..., "more") follow at the right when
  there is room. Expanded (Win+X, View > Preview, or a drag on its top edge; 126 rows, up to 246) the picture is 96 px and the
  rows show the editable Metadata fields too ("Add a description", "Add tags", "Add comments"), which a click edits in place, as
  in the task band. The band is a horizontal gradient, dark at both ends and light in the middle as 5048's, made from the
  shellstyle's colours (classic: the active caption's), the text white. View > Details Pane hides it (`details_pane`); its
  size is remembered (`details_pane_compact`, `details_pane_height`).
- **The views**: the Longhorn views (Icons at every size from 16 to 256 px, Tiles, Details with the Metadata columns) and XP's
  own List and Thumbnails. The toolbar's Views drop-down is Vista's views menu: Extra Large, Large, Medium and Small Icons
  beside a slider whose thumb sizes the Icons view live between them, then List, Details, Tiles and Thumbnails. View > Zoom,
  Ctrl+wheel and Ctrl+plus/minus size the Longhorn views as in the Longhorn look; a folder never shown opens in the Longhorn
  default (Icons at 48 px).

## The places bar (flxp, XP look)

The XP look's Open and Save dialog and the Explorer's XP frame share XP's places bar, the column of large icons at the
left of XP's Open dialog: My Recent Documents, Desktop, Home (in My Documents' place: flxp calls the home folder Home
everywhere; there is no My Network Places, flxp has no such folder), My Computer, then every bookmark (the same bookmarks
file as the Longhorn pane's Bookmarks group and the Bookmarks menu, re-read when it changes), each one more entry of the
same kind. It is XP's bar measured on XP's template: 58 x 208 dialog units, 87 x 338 pixels in Tahoma 8, a fifth of that an
entry (67 px; 66 in the classic look, whose client edge takes 2 px a side), the 32 px icon and up to two lines of the name
under it, the visual style's Placesbar parts (Luna: its light bar, the white box of the folder shown; classic: XP's grey bar
with white names). XP never had more than its five places; here the bookmarks after them scroll, with the wheel, the keys or
a scroll bar that shows when they do not all fit (ours: in the dialog it narrows the entries, in the Explorer the bar widens
by it). A click opens an entry; the keys are a toolbar's (Up, Down, Home, End, Enter or Space opens, Delete removes a
bookmark); the menu has Open, Open in New Window (the Explorer) and Remove Bookmark. A bookmark whose folder is not there is
greyed; whether it is there is asked on a thread of its own, so one on a mount whose server does not answer shows as it is.

In the Explorer it is an Explorer bar, as Folders is, and one of them shows at a time: View > Explorer Bar > Places, remembered
as `places_bar = 1 | 0` in flxp.ini. Unset, it shows in a window started on no folder, on My Computer or on the Desktop (the
window flxp opens without an argument, the taskbar's and the start menu's), not in one opened on a folder. The Longhorn frame
has the places pane instead and no places bar.

## The Open and Save dialog (flxp-filedialog)

lhde's programs and, through the xdg-desktop-portal backend `flxp-portal`, other programs' file choosers show XP's Open and
Save dialog (or the Longhorn one under a Longhorn theme). The File name box takes what is typed as it is: it does not complete
the name inline (XP's AutoComplete only suggests unless "Use inline AutoComplete" is on, and it is off by default), so
`python3` and Enter in a folder that also holds `python3-config` opens `python3`. A name with `*` or `?` filters the list,
a folder's name (or a path ending in `/`) goes there, quoted names choose several files.

The Longhorn dialog is built on the Explorer's header and places pane, which a process has once: a program that has its own
Longhorn header (mupf) or is the Explorer shows it from `flxp-filedialog` beside it (the program's folder), a process of its
own transient for and modal to the program's window, the result coming back on a pipe; it ends with the program. In such
a program a dialog with controls of the caller's own (a template, as luxpad's Encoding box) is the XP one: they cannot
cross to another process.
`flxp-filedialog --help` lists its options (`--print-read-only`, `--allow-missing`, `--create-prompt`, `--read-only-box`,
`--app-location`, `--exit-with-stdin` are the ones this needs beyond the zenity-style set).

## Show in Folder (org.freedesktop.FileManager1)

Firefox's and Chromium's "Show in Folder", and other programs that show a file in the file manager, ask the session bus for
`org.freedesktop.FileManager1`. flxp-desktop owns the name while it runs; ShowItems opens each item's folder in an Explorer
window with the item selected (`flxp --select ITEM`, one window per folder), ShowFolders opens the folders (`flxp DIR...`),
ShowItemProperties shows the items' Properties sheet on General (`flxp --properties ITEM...`). Without a session, the bus
starts `flxp-desktop --filemanager1` from the service file `make install` puts in `DBUSSERVICEDIR`: the same service with no
desktop, which leaves after five idle minutes or when a starting flxp-desktop takes the name over. The bus starts it with its
own environment, so `DISPLAY` must be in it (`dbus-update-activation-environment DISPLAY`; the bus lhde-session starts has it). Another
file manager that already owns the name keeps it (flxp-desktop says so on stderr); `FLXP_FM1_DEBUG=1` logs every request.

## How the Explorer lists a folder (flxp)

A local folder is listed as it is read: every entry's name, then its stat (size, date, folder or file, read-only), and the
stored properties when a Details column, the sort or the filter needs them, before the list is filled; on a local disk that
takes milliseconds even for thousands of entries. On a network mount (NFS, SMB, 9p, sshfs and the other FUSE network file
systems: the same test as the thumbnails' below) each of those costs a round trip to the server, so a folder of 2000 photos at
50 ms would stay blank for minutes. There the list is filled from the directory's names alone (readdir: the name, whether it is
a folder, the type and icon from the name) and shown at once; the stats, and the stored properties a column, the sort, the
filter or the task band's description needs, come in from eight worker threads, the top of the list first, and the rows are
updated in place as they arrive, a batch at most every quarter of a second, without losing the selection, the focus or the
scroll position. Size and Date Modified are empty until an entry's stat is in, and a link to a folder shows as a file until
then. Sorted by Name the order is right from the start; sorted by size, date or a stored property the list keeps its order
while the data comes in and is sorted once when the last of it is in, so it moves under the mouse once. The status bar counts
the entries at once and adds up their sizes as they come. Nothing the Explorer does on its own reads an entry of such a folder
on its window's thread: the infotip shows what the list has read, the Tiles view and the details leave out a picture's
Dimensions, the status bar and Open With take a file's type from its name, the folder tree and the breadcrumb's drop-downs know
folders from the directory entries (every folder in the tree has its [+] until it is opened, as XP's tree has on a network
share, rather than a look inside each), whether an entry is on a network mount is asked once for the folder, and the folder's
inotify watch (which on FreeBSD looks up every entry) is added on a thread of its own. Opening a folder does not wait for it
either, as XP's Explorer never blocks its window on a share: the window shows the folder at once (its title, address, Back,
the tree) with an empty list and "Listing the folder..." in the status bar, a thread of its own reads the names (its opendir
also says whether the folder is still there; when it is not, the window goes back where it came from, with a beep), and the
list comes in when they are; the folder tree looks inside a folder the same way, its node getting its children when they
are in. A folder whose server does not answer holds that thread and nothing else: the window, its menus and Back work, a
later folder is read by another thread (four at most at once; a fifth waits for one of them), and what the stuck one reads
when the server answers is dropped if the window has gone elsewhere. Before a folder is opened (a bookmark, the address,
a folder on the command line, the current directory flxp was started in) whether it is a folder and on a network mount is
asked on a thread of its own: a path that gives no answer in a quarter of a second is taken for a folder on a network mount
and opened as above, so a bookmark on a mount whose server is down costs the window a quarter of a second, not the hang.
Nothing the Explorer or the Open dialog reads when it starts touches a bookmark's folder (the places pane, the places bar
and the Bookmarks menu show a bookmark by its name). F5 reads the names and every stat again (the rows
shown stay until the new list is in), a change seen on disk (inotify: what this machine changed) reads the names again and
stats the new entries; when only stored properties come in (the selection's, a column's) just those rows are set again. What you ask
for yourself (opening a file, Properties, Add Tag, copying) still reads the files it needs while you wait.
`FLXP_TRACE_STALLS=MS` prints every message the window's thread spent MS milliseconds or more on (`stall: 123.4 ms message
0x020a list`: a wheel turn on the list with the repaint it does at once; with 0, every message), and
tests/headless/slowpath-ui.sh counts what the window's thread asks a slow folder.

## The Explorer's views (flxp)

In the Longhorn frame (and the Longhorn file dialog) the Explorer's list has build 4074's three views, each at an image size:

| view | sizes | layout |
| --- | --- | --- |
| Details | 16-32 px | the table; the size is the rows' image (17 px rows at 16) |
| Tiles | 32-96 px | the image at the left, the name and, from 48 px, two grey "Label: value" lines right of it (a folder its Type; a picture Dimensions and Type; a drive Percent Full and Free Space; another file Type and Size); 218 x 56 at 48 px |
| Icons | 16-256 px | the image above, the name below (two lines, then an ellipsis); Large 128-256, Medium 48-128, Small 16-48 |

The Explorer chooses its view in one place, the command bar's Views drop-down (Details, Tiles, Icons, Hide File Names, Show
Thumbnails) with its Zoom slider beside it, as build 4051 did: 4051's Explorer has no view control under the left pane.
`view_menu = pane` in `flxp.ini` (default `toolbar`) adds 4074's view button at the bottom of the left pane, which 4074 had in
that place; the file dialog, which has no command bar, always has it. The view button is 4074's: its left part shows the view's
picture and goes to the next view (Details, Tiles, Icons, each at the size it had last); its arrows open the slider, a white popup
with the five stops' pictures (Details, Tiles, Large, Medium, Small Icons) beside a vertical slider. Dragging the thumb (or
Up/Down) sizes the view as it moves, growing downwards through Details and Tiles, then jumping to 256 px at Large Icons and
shrinking downwards to 16 px at Small Icons; a click on a picture shows that stop at the size it had last and closes the popup;
Escape, Enter or a click elsewhere closes it. The pictures are the 4074 pack's (`packs/4074/imageres`, imported by `lhde-import`);
without it the control draws plain shapes.

Choosing a view otherwise: View > Details, Tiles, Icons (also in the list's context menu and the header's Views drop-down); Ctrl+1
Details, Ctrl+2 Tiles, Ctrl+3, 4, 5 Large, Medium, Small Icons (4074's five slider stops, top to bottom), Ctrl+0 the default view;
Ctrl+plus, Ctrl+minus, Ctrl+wheel and View > Zoom make the view shown a step bigger or smaller within its range (4051's levels 16
21 27 36 48 64 84 111 147 194 256 and the range's ends). Each of the five stops remembers the size it was last shown at, and
"Icons" is the icon stop used last, so going back to a view brings its size back; the sizes are kept for every window in
`~/.local/state/lhde/flxp-view-sizes`. Every folder keeps its own view, size and Hide File Names (and its Details columns, "Descriptions
and tags") in `flxp-views` beside it (`remember_views`, Tools > Folder Options); a folder never opened gets `default_view_longhorn` (Icons at 48 px unless Folder
Options says otherwise).

The breadcrumb names your home folder "Home" (Home > Documents), as the namespace places it under the Desktop. Folder Options'
"Display the full path in the address bar" (`breadcrumb_home = 0` in `flxp.ini`) shows a folder under it by its real path instead,
My Computer > Local Disk (/) > home > you > Documents; the default is `breadcrumb_home = 1`.

View > Show in Groups (`groups = 1` in `flxp.ini`) groups Tiles and Icons by type, under the theme's group headers (4074's
GROUPHEADER band with the title and its count, the collapse button at the right end; a click on a header folds the group).

Selecting with the mouse: a click selects one item, Ctrl+click adds or removes one, Shift+click selects the items from the
last one clicked to this one in list order, in every view, and Ctrl+Shift+click selects the rectangle between the two in the
icon views (Icons, Tiles) and adds the range in Details and List. XP selected the rectangle on Shift+click in its icon views; the
linear range there is lhde's choice. Shift with the arrow keys still selects XP's rectangle in the icon views. The same holds in
XP's frame and in the file dialog.

Hide File Names (View menu) shows Icons without names, in cells hugging the images; it belongs to the folder and to Icons: Details
and Tiles always show the names, and the names stay hidden when the folder comes back to Icons.

Thumbnails show in every view and are just bigger or smaller images: a picture in a photo frame that follows its aspect ratio (a
soft shadow, a grey line, a mat graded from white to light grey; no frame below 32 px), any other file its own icon at the size, a
folder 4074's photo standing in the open folder where the build has that art (shell32 #389/#390 of the 4074 resources; the
folder's `folder.jpg` first, else its first picture), else the folder icon with up to four pictures on it. There is no square
behind them; selection and hover are the theme's `Explorer::ListView` LISTITEM underlay (Slate tan, Jade blue; in Icons around
the icon and its label, not the whole cell), the classic highlight in styles without it. View > Show Thumbnails (and Folder
Options) turn them off for every folder (`thumbnails = 0` in `flxp.ini`). The thumbnails are cached in `~/.cache/thumbnails`
(the freedesktop spec, shared with other programs: 128 px in `normal/`, 256 px in `large/`), so a picture is decoded once and its
thumbnail read back after that.

On a network mount (NFS, SMB, sshfs and other FUSE network filesystems) reading a 5 MB photo for a 96 px thumbnail is what
takes the time, so a thumbnail comes in three stages there. First the cache: while it has a current thumbnail nothing else is
read. Then a JPEG's own EXIF thumbnail, the small picture (usually 160 x 120) a camera stores in the file's first few kilobytes
(APP1 Exif, IFD1's JPEGInterchangeFormat): flxp reads at most the first 64 KB of the file in one go, decodes it, turns it as the
EXIF Orientation says and shows it at the thumbnail's size at once. Every item asked for gets these two stages before any full
decode starts, so a folder's thumbnails appear in a second or two. Last the full decode, which replaces the EXIF thumbnail, but
only while the pictures read whole for the folder stay within `thumbnails_network_budget` megabytes (64 by default, counted
from when the folder is opened): a folder of 2000 photos does not pull 10 GB, and the rest keep their EXIF thumbnail (or their
icon, a picture without one). The EXIF thumbnail is never written to the cache, where it would stand for the full thumbnail
for every other program; the full one is, so the folder's next visit finds those. `thumbnails_network = 0` reads nothing over
the network for a thumbnail. A local folder skips the EXIF stage: the cache, then the full decode, as always.

flxp decodes JPEG, PNG, WebP, BMP and ICO itself. Any other file gets a thumbnail when a **thumbnailer entry** takes its type (by
its name; the nearest parent type's entry when its own has none): a PDF, PostScript or DjVu page, a video's frame, a GIF or TIFF.
The entries are the freedesktop ones every file manager reads: `*.thumbnailer` files with `TryExec`, `Exec` (`%i` the file, `%o`
the PNG to write, `%s` the size, `%u` the URI) and `MimeType`, in `~/.local/share/thumbnailers`, then each
`$XDG_DATA_DIRS/thumbnailers` (`/usr/local/share`, `/usr/share`), then lhde's own; a name in an earlier directory hides the same
name later, and in one directory they go by name. lhde ships four, installed to `$PREFIX/share/thumbnailers` (read from the
source tree's `share/thumbnailers` when flxp runs uninstalled) and tried after every other entry, so a thumbnailer a
distribution installs (evince's, ffmpegthumbnailer's) wins for its types: `lhde-pdf` (poppler's `pdftoppm`), `lhde-xps`
(MuPDF's `mutool draw`: XPS, OpenXPS, EPUB, comic books, and PDF where pdftoppm is missing), `lhde-postscript` (Ghostscript under
`-dSAFER`; PS and EPS) and `lhde-djvu` (djvulibre's `ddjvu`, through pdftoppm). An entry whose program is not installed is
skipped (checked once). The program runs as a child of the thumbnail loader, one at a time per loader and counted among the two
decodes at once, with stdin, stdout and stderr on `/dev/null` and only `PATH`, `HOME`, `LANG`, `LC_ALL` and `TMPDIR` of the
environment, in a process group of its own that is killed after 10 seconds; its PNG goes to a temporary file in
`~/.cache/thumbnails`, is not read above 16 MB, and is stored like any thumbnail (the page drawn like a picture, in the photo
frame; the XP Details pane and the 4051 band show it as a picture's preview). A document that fails or times out gets the
failure marker and is not tried again until it changes. On a network mount a thumbnailer reads its file whole, so it runs
within the folder's `thumbnails_network_budget` (and not at all with `thumbnails_network = 0`), after every EXIF stage, and a
folder's own picture is made from its pictures only.

Memory is bounded whatever the folder holds. A picture is never decoded at full size for its thumbnail where the format allows it:
a JPEG decodes at 1/2, 1/4 or 1/8 of its size (DCT scaling) straight from the file, a PNG is reduced row by row as it is read, a
WebP rescaled by libwebp; what can only decode whole (an interlaced PNG, BMP, ICO) gets no thumbnail above 25 megapixels, nor a
file of those formats above 64 MB, nor a JPEG whose decoder would need more than 160 MB (a huge progressive one). At most two
pictures decode at once in a flxp process, whichever view or pane asks for them. A view asks only for the items on screen and a
screen's worth around them, drops what it asked for when you scroll away before it was made, and keeps at most 64 MB of thumbnails
(256 at 256 px, about 1800 at 96 px) plus those on screen; the least recently seen go back to their icon and are read from the
disk cache again when they come back. With `FLXP_TRACE_THUMBS=1` flxp prints each decode (the picture's size and the size it was
decoded at, or the thumbnailer entry that made it and why it failed, its stderr passed through) and, after each batch, the images the view holds, their bytes against the budget, how many were evicted and how many
are pending.

In the XP frame the Explorer keeps XP's views: Thumbnails (squares of `thumbnail_size`), Tiles, Icons, Small Icons, List,
Details; Ctrl+1 Details, 2 Icons, 3 Thumbnails, 4 List, 5 Small Icons. Tiles is XP's: the 48 px icon at the left of a tile and the
name right of it (wrapped to two lines when it does not fit), with up to two grey lines of values under it, as XP's TileInfo gives
them: a file its type and size, a picture its dimensions and type; a folder or drive has none of its own, so it shows the name
alone. The column the folder is arranged by (View > Arrange Icons by; not Name) comes first, so arranged by Type a folder shows
"File Folder". The tile is sized as XP's list view sizes it (the icon and twenty 'm's of text wide, 56 px high in Tahoma 8 pt);
a selected tile's text block is filled with the highlight colour and its icon blended with it. A program's version details and
a song's artist and album, which XP's tiles show, are not read: those files show type and size. The View menu, the list's
context menu, the Views drop-down, Folder Options' default view and the XP-look file dialog's View Menu (Tiles, Icons, List,
Details) list it; a folder shown in Tiles keeps it (`tiles` in `flxp-views`, which the Longhorn frame reads as its Tiles).

**Toolbar size.** The size of what sits above the folder is in one place, the last entry of View > Toolbars, and that entry shows
only what the window's chrome has, in the words of its era:

- the XP frame: **Icon Options** > Large Icons / Small Icons, the "Icon options" of XP's Customize Toolbar dialog without the
  dialog. The Standard Buttons toolbar changes at once between the 24 px and the 16 px strip, the labels staying on the right of
  Back, Search and Folders as XP's default "Selective text on right" (`toolbar_icons = large|small` in `flxp.ini`; other open
  windows take it when they start).
- the Longhorn frame: the header's elements as checks (Back/Forward Buttons, Title, Address (Breadcrumb), Search, Favorites: 4074's
  system-menu Toolbars), then **Toolbar Size** > Small / Medium / Large / Extra-Large (4074's system-menu Toolbar Size). The header
  refits at once (`header_size`, `header_buttons`, `header_title`, ... in `flxp.ini`; without a `header_size` of its own the
  theme's `Explorer.navbar_preset`, which Display Properties' Shell tab sets). The Longhorn frame's toolbar has one icon size, so
  Icon Options is not shown there.
- the Longhorn file dialog: View > Toolbars, the same elements and Toolbar Size, kept apart from the Explorer's
  (`filedlg_header_size`, small unless set; the elements fall back to the Explorer's).

### New files in bold

A file or folder that is newer than the last time you looked at its folder is drawn in bold, in every view of the Explorer
and the file dialog (in Details its name); a choice after ROX-Filer, XP had nothing like it. "Looked at" is when a window last
left the folder, for another one or by closing: that time is kept per folder in `flxp-views` (`seen=`), so what is bold is
what appeared or changed since the last visit, not since some minutes ago, and the visit after that shows it plain. A folder
never left shows nothing bold. The date compared is the entry's Date Modified (on a network mount the entry turns bold when
its stat comes in). `new_files = 0` in `flxp.ini` turns it off (and nothing is written).

## The Explorer's details and task band (flxp)

What the Explorer says about the folder shown or the selection comes from one model (`flxp/shell/details.h`) shown two ways.
Per kind of item (file, picture, song, folder, drive, a virtual folder such as My Computer) it lists properties from a small
registry: the derived Type, Attributes, Date Modified, Size, Dimensions, File System, Free Space, Total Size, and the stored
Description (`user.lux.desc`), Tags (`user.xdg.tags`), Comment (`user.xdg.comment`), Color (`user.lux.color`) and Run as
(`user.lux.run`), the extended attributes of docs/ANNOTATIONS.md (how to edit them: "Metadata" below).

**XP frame: the Details section.** The task pane's last section, under Places and Bookmarks, is XP's Details rollout. With nothing
selected it describes the folder itself (its name in bold, "File Folder", Date Modified; My Computer "System Folder"; a drive "Local
Disk", File System, Free Space, Total Size); with one item its name, type and its kind's lines in XP's order and wording ("Date
Modified: Today, October 31, 2026, 12:45 PM", "Size: 23.1 KB", "Dimensions: 800 x 600", "Attributes: Read-only, Hidden"), the
extended attributes when they are set; a picture gets its thumbnail above the name (at most 150 x 100), except in the Thumbnails
view and where thumbnails are off (`thumbnails = 0`, or a network mount with `thumbnails_network = 0`); a folder gets none, as
in XP (its mini previewer is for items that are not folders). Several items: "N items
selected." and the files' "Total File Size" (for up to 100 items). Like XP the section starts folded except in My Computer; its
chevron folds and opens it, and from then on it stays as it was left (`places_details = 0|1` in `flxp.ini`).

**The XP-extended look: the details pane**, the task band at the bottom in Vista 5048's idiom ("The XP-extended look").

**Longhorn frame: the task band** (View > Task Band, `taskpane = 1` or `--taskpane`). Build 4051's band under the command bar:
left to right the preview, the details and the tasks. Nothing selected: the folder's image faded at the left with "N items / in this
folder" over it, and the folder's tasks (Make a new folder, Search, Open a terminal here, Add to Bookmarks, folder Properties) in
columns, "more" opening the rest of the folder's menu. One item: its thumbnail in a white frame (a picture) or its 128 px icon (48
in the compact band), a folder the picture the Icons view shows for it (the folder with up to four of the pictures inside, or
4074's photo standing in the open folder), made at that size from the same recipe and thumbnail cache in the background,
hanging a little below the band over the left pane, then its name, its values in two columns (size, date, type; a picture's size,
date and dimensions) with "Add a description", "Add tags", "Add comments" where those attributes are empty, and "all properties..."
(the Properties dialog). The description, tags and comment, or their invitations, are editable: a click opens an edit box in the
row's place. Several items: a stack of up to seven thumbnails, the focused one in front, "N items selected" and each
value shared by all or "(multiple values)". The item tasks (Open, Rename, Copy, Delete, Properties) follow when 200 px are left
right of the details. View > Preview switches between the expanded band (126 rows, its bottom edge drags it up to 246) and the
compact one (48 rows: the count or the name on one line, a small icon or thumbnail, the tasks side by side); dragging the edge
above 87 rows expands it, below compacts it (`taskpane_compact`, `taskpane_height` in `flxp.ini`). Thumbnails follow the same
`thumbnails` and `thumbnails_network` settings as the views; without them the icon shows. The theme puts the band at the top
or the bottom (`Explorer.taskpane`): the 5048 and 5112 themes have it under the list and the left pane, across the window's width,
which comes close to Vista's details pane; there it is the same band mirrored, the picture hanging above it over the left pane
(whose view button, with `view_menu = pane`, moves up out of its way and opens its slider upwards) and its top edge dragging it.

The task band's keys: the theme says where it goes (`Explorer.taskpane = top | bottom`); `flxp.ini` holds the user's choices,
all spelled `taskpane*`: `taskpane` (shown, `0 | 1`), `taskpane_compact` (`0 | 1`), `taskpane_height` (the expanded rows,
87..246, default 126) and `taskpane_background` (`menubar`, default: the command bar's strip; `aurora`: the Longhorn demo's
aurora bitmaps from `resources/demo`, a taste choice).

## Metadata: descriptions, comments, tags, colours, run as (flxp)

A file or folder can carry a **description** (one line: what it is), a **comment** (free text of as many lines as it needs),
**tags**, a **colour** and a **Run as** command. They are extended attributes on the file itself (`user.lux.desc`,
`user.xdg.comment`, `user.xdg.tags`, `user.lux.color`, `user.lux.run`; the names luxfs's `x` and `lsx` use,
docs/ANNOTATIONS.md), so there is no database: they need a file system that keeps user attributes (ext4, btrfs, xfs, zfs, tmpfs;
not FAT or many network mounts, where editing says so). A line break typed or pasted into a description becomes a space.
Tags are stored comma-separated (`reference,4051`); typed, they may be separated by commas or semicolons, spaces around them
are dropped, a tag given twice is kept once. A colour is one of ten names (Red, Orange, Yellow, Green, Teal, Blue, Purple,
Pink, Brown, Gray), stored in lower case (`red`). Emptying a value removes the attribute. A value of any length is read whole;
when an item's current value cannot be read (not readable by you, an I/O error), Add Tag, the Properties sheet and the task
band's editor change nothing and say so, rather than replace what they did not see.

**Run as** is a command for that one file, in place of its type's program: `python3 %f`, `wine %f`, `xdg-open %f`. A double
click, Open or Enter on the file runs it with `%f` replaced by the file's path (quoted; without `%f` the path goes at the
end; `%%` is a percent sign), through `/bin/sh` in the file's folder, without asking, as a Windows shortcut runs its target.
Open With still offers the programs of the file's type. It is yours: it travels with the file only where the file's
attributes travel (below), so a file downloaded or copied without them has none.

Where they show:
- **Details view columns.** Right-click the column header for a check per column (Name, Size, Type, Date Modified, Description,
  Tags, Comment, Color) and More..., or View > Choose Details... (XP's dialog: check, Move Up / Move Down, Show / Hide, the selected
  column's width); drag a column header to move the column. A click on a column header sorts by it (files without a value first).
  As in XP every column keeps its place in the order and its width whether it is shown or not: hiding one takes it out, showing
  it again puts it back where it was, at its width, and nothing else moves. Choose Details lists the columns in that order, the
  hidden ones at their places, so Move Up / Move Down also place a hidden one. Name is always shown. The attributes are only read
  while one of their columns is shown or sorted by (or the filter looks at them). Comment shows the first line and "…" when
  there are more; Color, hidden by default, a small square in the colour and its name.
- **Columns per folder.** As XP's view state, each folder keeps its own columns: what you change in one folder (the set, the
  order, the widths) stays with that folder, in its line of `~/.local/state/lhde/flxp-views` beside its view (only when it
  differs from the default); a folder of its own gets the default, `~/.local/state/lhde/flxp-columns`. Tools > Folder Options'
  Apply to All Folders makes the current folder's columns the default and forgets every folder's own, Reset All Folders goes
  back to XP's four (Name, Size, Type, Date Modified) and forgets them too. With "Remember each folder's view settings" off
  (`remember_views = 0`) the columns are one set for every folder, kept in `flxp-columns`.
- **The infotip.** Resting the pointer on an item shows XP's tip: Type, Date Modified and Size, then Description, Tags,
  Comment (its first line), Color ("Color: Red") and "Runs with: python3" (the command's program) when they are set. In
  XP's Details the item is its name (the tip shows over the Name column); in the Longhorn frame's Details, which selects
  whole rows, the item is the whole row, for the tip as for the hover and a click.
- **The panes.** XP's Details rollout lists them when set (read-only, as XP's did; "Color: Red"); 4051's task band shows the
  description, tags and the comment's first line for one item, with "Add a description", "Add tags", "Add comments" when
  empty, and the colour as a square after the item's name. Run as shows in neither.

Where a colour shows (the column's square and name, the band's square, the lines) is a first choice and may change.

How to edit:
- **The context menu** (Explorer and desktop): Add Tag... (one or several items: each keeps its tags and gets the new ones; the
  drop-down offers the known tags: the items' own, the ones you added lately, `~/.local/state/lhde/flxp-tags`, and those of
  the other files in the folder) and Properties (one or several items: the sheet below; the rest of the editing is there).
- **Properties**, the item's Properties sheet (XP's file Properties, titled "a.txt Properties", or "a.txt, b.txt, ...
  Properties" for several): General, where it opens as XP's does, shows the icon, name, type, Opens with and its Change...
  button (XP's Open With), location, size ("1.29 KB (1,331 bytes)"), what a folder contains and the dates (several items:
  "N Files, M Folders", "All of type ..." or "Multiple Types", "All in ..." or "Various Folders", the total size). **Metadata**,
  one tab away, has:
  - *Description*, one line (a pasted text of several lines comes in as one).
  - *Tags*: the files' tags in a list, one a row, and above it a box whose drop-down offers the known tags (the files' own,
    the ones you added lately, the folder's). Type a tag (or several, `a, b` or `a; b`) or pick one, then Add or Enter; select
    rows (Shift and Ctrl for several) and Remove or Delete. With several files a tag only some of them have is grey; one you
    add goes to all of them, one you remove leaves those that have it, and each keeps its other tags.
  - *Color*: a row of squares, None first, then the ten colours; the chosen one is framed and named beside the label
    ("Color: Red", "Color: (several)" when the files differ). Click one, or Alt+L, the arrow keys and Space.
  - *Comment*, several lines (Enter starts a new line), with a scroll bar.
  - *Run as*: the command (`python3 %f`), Browse... to pick the program in the file dialog (it writes `PROGRAM %f`); empty,
    the file opens with its type's program again.

  luxfs's Author, Source, Build, Notes and To do are in the Advanced view only. Advanced >> shows every `user.*` attribute on
  the files with its stored value, any program's: F2 or a double click edits a value in place (Enter keeps it, Escape drops
  it), New Attribute... adds one (a name without `user.` gets it), Remove or Delete removes the selected ones, << Simple goes
  back. With several files a value they share is shown, else the edit is empty with "(several values)" in grey, and what is
  typed is written to every file. OK writes and closes, Apply writes and stays, Cancel or Escape drops; an emptied value
  removes the attribute. It writes as the Explorer does (the same code), so tags typed "a; b" are stored `a,b`; a file it
  cannot change (read-only, not yours, no user attributes there) is named in a message box and the sheet stays. After OK the
  Explorer refreshes the rows and the panes.
- **luxattr**, the same sheet from a terminal: `luxattr FILE...` opens it on Metadata (`--general` on General), for the files
  given (a folder is a file too), without Change... It needs no session and nothing imported: on a bare X display it draws in
  wux's classic defaults; in a session it follows the theme like every lhde program. Exit status: 0 something was written,
  1 nothing, 2 a usage error or a missing file.
- **The task band:** click a value or its invitation, type, Enter (or click elsewhere) keeps it, Escape drops it. A comment of
  several lines and the colour's square open the Properties sheet on its Metadata page instead.
- From a terminal: `x desc FILE "text"`, `x +tag FILE a b`, `lsx -t DIR` (luxfs), or `setfattr` / `getfattr`. The Explorer
  follows a change made elsewhere (inotify reports attribute changes).

**Filtering.** The Longhorn frame's "Filter by" box at the top of the left pane (4074's) and the header's
search box keep the list to the items that match what is typed, narrowing it in place at every key (the view and the sort stay).
Each word, separated by spaces, must match somewhere: in the name, the description, a tag or the comment, as a part of the value,
ASCII upper and lower case alike (`red work` finds a file tagged `red,work` and one named `redwork.txt` whose comment says "work"). A
word can name the field it looks in: `tag:x` (or `tags:`) a tag containing x, `desc:x` (`description:`), `comment:x`, `name:x`;
the field alone (`tag:`) keeps the items where it is set. Double quotes make one word of several (`desc:"red sunset"`); any
other `word:` is a plain word. While a filter is on the status bar says "N of M items". Escape in the box empties it and the
whole folder shows again; Enter goes back to the list keeping the filter; another folder starts unfiltered. The filter belongs to
the window and is not remembered. The attributes are read once per folder when a word needs them (or a column shows them) and
follow changes on disk. In a folder under a root with a catalogue (`lhde-cat`, below) they come from the catalogue, one query
for the folder, for every item the catalogue observed as it is now (its size, mtime and ctime), which on a network mount is
one stat per item instead of an attribute call per property; flxp's own edits go into that catalogue's journal.

**The catalogue (lhde-cat).** A catalogue keeps a whole tree's files and attributes in a database for quick queries and edits
(docs/CATALOGUE.md): `lhde-cat add-root photos ~/Pictures`, then `lhde-cat index photos` (or `import-du photos LISTING` for a
`du -a` listing first), then `lhde-cat find photos --tag family --since 2019 --type 'image/*'`, `lhde-cat tag FILE +family`,
`lhde-cat set FILE desc "..."`, `lhde-cat show FILE`, `lhde-cat stats photos`. With `--authority catalogue` the edits stay in
the catalogue until `lhde-cat commit photos` writes them to the files, refusing any value changed on a file since it was
last read (`lhde-cat conflicts`, `resolve`).

They travel with the file where its attributes travel: a move on the same file system, flxp's own copy and move (also across
file systems), `cp -a` (or `--preserve=xattr`), `rsync -X`, `tar --xattrs`. They do not travel with `cp` without `-a`, most
archive and sync tools by default, or git.

## Screenshots (luxshot)

Super+Shift+F takes the whole screen, Super+Shift+W the active window with its frame (luxwm's frame, from the window's
`_NET_FRAME_EXTENTS`), Super+Shift+S a rectangle (Windows 10's snip key): the screen freezes, the pointer becomes a
crosshair, drag the rectangle (Escape or the right button cancel). A click instead of a drag (the pointer moved 2 pixels or
less) takes the whole screen, every monitor in one picture as XP's Print Screen did; Shift+click takes the window under the
pointer with its frame, as XP's Alt+Print Screen took the active one (the desktop under the pointer: the whole screen). Print
is left free (it may be your compose key); the keys file can bind it ("Keys in the session" above). A window comes up at once
with the picture scaled to fit and its size, and:

- **File name** `Screenshot YYYY-MM-DD HHMMSS.png` (" (2)" when that second has one already) and **Save in** your pictures
  folder (`XDG_PICTURES_DIR`, from `~/.config/user-dirs.dirs`, else `~/Pictures`; made when missing); **Browse...** is the Save As
  dialog. A name without `.png` gets it; a name with a `/` is a path of its own.
- **Description** and **Tags**: written on the file as the Explorer writes them (`user.lux.desc`, `user.xdg.tags`; tags separated
  by commas or semicolons, "Metadata" above), so the Explorer shows them at once. An empty box writes nothing.
- **Save** (Enter) writes the PNG and closes; a file of that name is replaced only after asking. **Copy** puts the picture on the
  clipboard as `image/png` (paste it into GIMP, a browser, a chat); luxshot then stays, without a window, until another program
  takes the clipboard, since an X clipboard lives in the program that offers it. **Open Folder** opens the folder in the Explorer
  with the file selected (`flxp --select FILE`) once it is saved. **Cancel** (Escape) discards the picture.

From a script: `luxshot [--screen | --window [--no-frame] | --region] [--delay S] [--desc TEXT] [--tags A,B] FILE.png` writes
FILE.png (with the description and tags) and exits without a window; without FILE the window comes up. Exit status 0 saved or
copied, 1 cancelled or failed, 2 a usage error. `session/lab.sh shot` keeps using ImageMagick's `import` (it needs nothing built).

## luxpad, the notepad

`luxpad [FILE]` is XP's Notepad (ReactOS's, ported to wux): the title "Untitled - luxpad" or the file's name, File (New,
Open..., Save, Save As..., Exit), Edit (Undo, Cut, Copy, Paste, Delete, Find..., Find Next F3, Replace..., Go To..., Select
All, Time/Date F5: XP's "11:41 PM 11/12/2026"), Format (Word Wrap, Font...), View (Status Bar), XP's keys (Ctrl+N, O, S, F, H,
G, A; Shift+F3 finds upward; Ctrl+Shift+N a new window). A file that starts with `.LOG` gets the time and date appended when it
opens. Closing with unsaved changes asks; a file dropped on the window (from the Explorer, any XDND source) opens.
`luxpad.desktop` (installed) claims `text/plain`, so the Explorer's Open With lists it and a double click on a `.txt` opens it
when no other default is set; in an lhde session it is the default for `text/plain` ("File types and programs").

Encodings, as Notepad's, with one difference: **ANSI means UTF-8 here** (the code page wux reads "ANSI" in), so "ANSI (UTF-8)"
and "UTF-8" write the same bytes. A file opens as: Unicode (UTF-16 LE) or Unicode big endian or UTF-8 with BOM when it starts
with that byte-order mark; else UTF-8 when it is plain ASCII or valid UTF-8 without NUL bytes; else UTF-16 when Notepad's
statistics say so (`IsTextUnicode`); else ANSI: a file that is not valid UTF-8 (Latin-1, a broken download), whose bytes that
are not UTF-8 are kept as they were and written back unchanged (they show as boxes). Save As has Notepad's **Encoding** box
under "Save as type" (ANSI, Unicode, Unicode big endian, UTF-8, UTF-8 with BOM) and ReactOS's **Line endings** box (Windows
CR + LF, Unix LF, Mac CR). The line ends are kept as read: a file's own kind is written back for every line (a file mixing
them gets its most common). The status bar is off until View > Status Bar turns it on, as in XP's Notepad, and stays as last chosen (luxpad.ini's
`statusbar`, for every luxpad window after); it says, from the left, Ln and Col (XP's: lines of the text, a column counted in
UTF-16 units from 1), the line ends and the encoding; XP hides it while Word Wrap is on, and so does luxpad (Go To is greyed
then too). A character above U+FFFF (an emoji, 𝄞) is typed, saved and reloaded intact; the caret and Backspace take it as one.
NUL characters in a file become spaces (the Edit control's text ends at a NUL), as Notepad does.

The font is Lucida Console 10 as XP's (a monospaced face when the Windows fonts are not imported: `fc-match monospace`); a
character it lacks comes from a linked face (Font linking above: the fixed-pitch MS Gothic, GulimChe, NSimSun, MingLiU for
East Asian text, a choice; an emoji in monochrome);
Font... is comdlg32's Font dialog over every installed family. What luxpad keeps: `~/.config/lhde/luxpad.ini` (`[luxpad]`
`font`, `font_size`, `font_weight`, `font_italic`, `wrap`, `statusbar`; what you chose) and `~/.local/state/lhde/luxpad.ini`
(`[window]` `x`, `y`, `width`, `height`, `maximized`; `[search]` `find`, `replace`, `match_case`, `whole_word`, `down`; what it
remembers), both written when it exits (docs/SETTINGS.md). No printing, no Help Topics; About is a message box.
`LUXPAD_TRACE=1` prints every status bar text on stdout (`status pos Ln 2, Col 3`), for scripts.

## luxview, the picture viewer

`luxview FILE` opens the picture and walks its folder's pictures in the Explorer's Name order (natural: `img2` before `img10`,
hidden files left out); `luxview FOLDER` starts at its first picture; several files make the list. It reads PNG, JPEG (turned
as its EXIF orientation says), BMP, ICO and CUR, WebP when built with libwebp. Under XP's styles and classic it is XP's
Windows Picture and Fax Viewer: the picture on the window colour with a grey 1 px frame, the toolbar of small buttons centred
along the bottom (Previous, Next | Best Fit, Actual Size, Start Slide Show | Zoom In, Zoom Out | Rotate Clockwise, Rotate
Counterclockwise | Delete, Print, Copy To, Edit | Help) with XP's tooltips, the name in the title ("Bliss.jpg - luxview"). Under
a Longhorn build's theme (slate4051, jade4074, ...) it is 4051's Windows Picture Viewer, measured on lh4051-195511.png: black, the
picture in a box 40 px in from the sides and the top (a 128 grey 1 px frame, 31 grey inside), the rotate and file buttons along
the top with Slide Show, Properties and Help on the right, Best Fit, Actual Size, Zoom In, Zoom Out and the filmstrip button
under the box with Previous and Next in the middle, the filmstrip of the folder's pictures below (the current one on 4051's
brown rounded cell), the zoom in the title ("Blue hills.jpg (84%) - luxview"). 4051's editing buttons (crop, red eye,
brightness, auto fix, undo) are not there; where the box goes without the filmstrip, and XP's toolbar band and margins, are
unmeasured (no shot of XP's viewer). The look follows a theme switch at once.

The glyphs are the viewer's own: shimgvw.dll's toolbar strips from the import (4051's under a Longhorn theme, XP's otherwise,
ReactOS's single bitmaps from the free import), drawn by luxview when none is imported. shimgvw.dll is part of the xp, 4051
and reactos imports; a Windows tree imported before it was gets it by importing those media again (files already there are
kept).

It opens at once: the window, the toolbar and the title are up before anything is decoded. The picture follows in two
stages: the thumbnail from the shared thumbnail cache when there is one, else a JPEG's own EXIF thumbnail (at most the first
64 KB of the file, as the Explorer reads it on a network mount), drawn blown up to size at once; then the picture
decoded at the size the window needs, on a thread of its own (a 6000 x 4000 JPEG in an 800 px window is decoded at a quarter
by libjpeg and resampled, never held whole). A run of Next never shows an older picture over the one asked for, and closing
the window while a picture decodes is safe. When the picture is complete, the next one in the direction you walk is decoded
too, so Next shows it at once; the two stay within 64 MB at the fitted size. Zooming in past what was decoded decodes it
larger (up to its own size, 32 megapixels at most; beyond that it is magnified); back at Best Fit a picture decoded larger
than 64 MB is replaced by one of the window's size. The filmstrip's thumbnails are the Explorer's (the shared cache, else
made and saved), asked for the cells on screen as they show; on a network mount those are read whole even past
`thumbnails_network_budget`, which bounds what a folder view of thousands reads, not a strip of a dozen cells. Until a
cell's thumbnail is in (or when it has none) the cell shows a stand-in, as XP's Filmstrip view shows a file's icon in its
thumbnail's place: the white frame a 4:3 thumbnail gets (46 x 34 inside 3 px of white), black inside, the file type's icon
at 32 px in the middle, on the current picture's brown cell for that one; the cached, the EXIF and the full thumbnail then
replace it in turn.

- **Previous / Next**: Left / Right, Page Up / Page Down, the mouse wheel (as XP's), Backspace / Space; Home and End the first
  and the last picture. The walk wraps around at the ends.
- **Best Fit** (Ctrl+B) fits the picture into the window, never enlarging it; **Actual Size** (Ctrl+A) is 100%; **Zoom In / Out**
  (+ and -, Ctrl+wheel about the pointer) go by 5, 10, 25, 50, 100, 200, 300, 500, 1000, 2000 and 4000%. A picture larger than
  the window moves with a drag or with the arrow keys, which walk the folder only when it fits.
- **Rotate Clockwise / Counterclockwise** (Ctrl+K, Ctrl+L) turn the picture in the view only; nothing is written to the file, and
  the next picture comes up as it is.
- **Start Slide Show** (F11, also 4051's Slide Show) shows the pictures full screen on black, a new one every 5 seconds; moving
  the mouse shows XP's slide show buttons in the top right (Start, Pause, Previous, Next, Close) for 3 seconds; Escape or F11
  ends it.
- **Delete** (Delete) asks as the Explorer does ("Are you sure you want to send 'NAME' to the Trash?") and moves the file to the
  Trash; the next picture comes up.
- **Copy To** (Ctrl+S) is the Save dialog: the file copied under the name and folder given.
- **Edit** (Ctrl+E, "Closes this program and opens the image for editing") opens the picture with the type's next program (the
  Open With list without luxview: an image editor when one claims the type) and closes luxview.
- **Properties** (Alt+Enter, 4051's Properties) is the Explorer's Properties sheet on General; Ctrl+Enter opens it on Metadata,
  for the description and tags ("Metadata" above).
- **Print** is greyed: lhde has no printing. **Help** (F1) lists the keys.

What luxview remembers: `~/.local/state/lhde/luxview.ini` (`[window]` `x`, `y`, `width`, `height`, `maximized`; `[view]`
`filmstrip`), written when it exits. `luxview.desktop` (installed) claims the types it reads, and luxview is the first choice of
the images role ("File types and programs"), so a double click on a picture opens it unless another viewer is the default.
`LUXVIEW_TRACE=1` prints what it shows and draws on stdout (`title ...`, `shown NAME picture 784x523 of 6000x4000 rss ...`,
`drawn 733x550 zoom 46%`), for scripts.

## luxfind, the query window

`luxfind` (Super+F, the start panel's Search, the Explorer's Search for files or folders) finds files in the catalogues
(docs/CATALOGUE.md: `lhde-cat add-root`, `import-du`, `index`) without touching the files: type a part of a name and the
list follows as you type, with the count of matches in the status bar. With Regular expression checked (Alt+X) the name
box takes a POSIX extended regular expression over the name (`photo.*\.jpe?g$`, `^[0-9]{8}_`), case ignored unless Match
case is checked (Alt+H); one with a literal part of three characters or more (`photo` in the first) is looked up in the
name index, one without is matched against every name, which the status bar says while it counts, and one that is not
an expression is said there too. The name box's drop-down holds the last ten queries with how they were matched (kept
when Enter is pressed in the pane, a result is opened or the window closes; `~/.local/state/lhde/luxfind.ini`, `[history]`
`name1` .. `name10`, `how1` .. `how10`: `regex`, `case`); `luxfind --regex RE [--case]` starts with one. Tags narrows to files carrying every tag given
(Enter or a pick from its list), Type to folders, pictures, music, video, documents or a MIME type, Look in to one root or a
folder under it (`luxfind DIR` starts there). Double click or Enter opens a result as the Explorer would, the context menu is
the Explorer's with Open Containing Folder. A root whose directory does not answer (an NFS mount of a machine that is off)
is named in the status bar; its results still show, and Add Tag or Tag Selected (the Tags box's text added to the
selection) records the tags in the catalogue as edits not written yet (the Pending column), as it does on a root whose
catalogue is the authority. Commit (the pane's button, File > Commit Pending Edits) writes them once the root answers;
`lhde-cat diff NAME` shows the same list. Ctrl+F the name box, Ctrl+W closes; Alt and the underlined letter reaches a box.
## mupf, the document viewer

`mupf FILE` opens a PDF, an XPS or OpenXPS document, an EPUB, a comic book (CBZ), FictionBook or MOBI file, a Markdown
file, or a Typst or LaTeX source (both below), drawn by MuPDF
(built when MuPDF's library is installed: docs/BUILDING.md); File > Open (Ctrl+O) is the Open dialog, and a file dropped on
the window opens too. XP had no PDF viewer of its own: the window is in the idiom of XP's programs, and where a choice had
a model it is Acrobat Reader 6's (2003): the menu bar (File, Edit, View, Go, Help) with Acrobat's items and keys, the pages
with a black frame and a dark shadow, the page layouts, the Find box in the toolbar. Around the pages is mupdf's grey
(112: the `mupdf` viewer's, measured; Acrobat's was the application workspace colour, 128), and they sit as mupdf shows
them: a page narrower than the window in the middle of it, in Single Page and Facing a page shorter than it in the
middle down it too (the continuous layouts start at the top, as Acrobat's); a larger one opens at its middle and
scrolls as far as its edge and the margin around it, no further, by any means (the bars, the keys, the wheel, a drag).
Resizing the window keeps what is in its middle there. The toolbar's order and glyphs (Zoom Out, Zoom In | Actual Size, Fit Page, Fit Width | the Find box, Find Next) are
mupf's, as is the status bar's page part, which is the page navigation under both looks: the previous and next arrows
around "Page N of M" (greyed at the first and last page); a click on the text makes the number an edit (type a number,
Return). After it come the page layouts as small toggle buttons (Single Page, Continuous, Facing, Continuous - Facing,
then Show Cover Page), the one shown pressed, all greyed for a document without pages (Markdown, EPUB): Acrobat 6 had
such buttons at the foot of its window, the glyphs are mupf's. The parts are as wide as they need (the page part as the
page count), the message part takes the rest. There is no shot of Acrobat 6 to measure.

Under the Longhorn themes (the session theme's `Explorer.chrome`, as for the Explorer) the window has the Explorer's header
at its top: the same band, title and breadcrumb, pixel for pixel, with Back and Forward as mupf's (their drop-downs
list the pages they go to), the document's title as the title, and as the breadcrumb the file's name, the outline's entries
down to the one the page is in ("Part II > Chapter 4 > 4.2") and "Page N of M". A segment's chevron lists the entries beside
it (the file's: the outline's top level) and goes to the one chosen; a click on a segment goes to its entry (the file's: page
1); a click on the breadcrumb's empty part is the address edit, which takes a page number. The header's search box is the
Find box (the toolbar's Find box and Find Next are gone; with `header_search` off they come back), the star is left out
(mupf keeps no favourites). Below the header is the Explorer's 4051 command bar: one row on the folder type's gradient with
the menu band and, on the same row after it, the toolbar, here the zoom and fit buttons alone. The header is the Small one
by default (4074's Toolbar Size > Small, as the file dialog's: one row under the frame's caption, which keeps the title);
View > Large Header gives it the Explorer's size (`header_size`, else the theme's), so the two can be compared; flxp.ini's
`mupf_header_size` wins over both. File > Open is the Longhorn dialog (from `flxp-filedialog`: "The Open and Save dialog").

It never waits on a document: MuPDF opens, draws and searches on a thread of its own while the window scrolls and zooms
with what is there; a page not drawn yet is white, a page drawn at another zoom is shown scaled until the new one comes,
and a page scrolled past before it is drawn is dropped (its drawing stopped). The pages around the current one are kept
drawn within 64 MB, two ahead and one behind drawn before you get there; a page too large to draw whole (past 24 MB: Letter
above about 270%) is drawn as the part in view.

- **Page Layout** (View, the status bar's buttons, Ctrl+6 .. Ctrl+9): Single Page (one page at a time; Page Down, Space at
  its bottom, the wheel past it go to the next), Continuous (the pages in a column, the default), Facing and Continuous -
  Facing (two pages side by side), Show Cover Page (Ctrl+5; with facing: the first page alone on the right, then 2-3, 4-5,
  as a book opens). The keys are a choice: Acrobat 6 had none and mupdf's digits are its page count (`123g`).
- **Zoom**: Zoom In and Out (Ctrl++ and Ctrl+-, Ctrl+wheel about the pointer) go by Acrobat's steps, 8.33% to 1600%; Actual Size
  (Ctrl+1) is 100%, 96 pixels to the inch; Fit Page (Ctrl+0) and Fit Width (Ctrl+2) follow the window's size, as does mupdf's
  fit height (H: the page's height in the window whatever its width; no menu item). Rotate
  Clockwise and Counterclockwise (Ctrl+], Ctrl+[) turn the view, not the file.
- **Pages**: Page Up and Page Down, Left and Right when the page fits the width, Home and End; Space scrolls a screen; the status
  bar's arrows and its page number (a click, type a number, Return) and Go To Page (Ctrl+G); mupdf's keys as well (`,` `.`
  the previous and next page, `<` `>` ten pages, `123g` page 123, `g` `G` the first and last, `j` `k` `h` `l` a line,
  `W` `H` `Z` fit width, height and page, `+` `-`, `/` the Find box, `n` `N` the next and previous match, `r` reload,
  `q` quit: docs/KEYS.md); Back and Forward (Alt+Left,
  Alt+Right) return over jumps (a page number, a contents entry, a link, Home, End). A drag moves the pages (Acrobat's hand); a click on a link follows it, to its
  page or, for a web address, with xdg-open. The wheel scrolls the system's wheel lines (three of 40 px a notch),
  Shift+wheel and a sideways wheel (a tilt wheel, a touchpad's horizontal scroll) across. The middle button is Firefox's
  autoscroll: held down and moved, the pages scroll toward the pointer, the faster the farther it is from where the button
  went down (Firefox's speed: nothing within 12 px), until it comes up; clicked without moving, the same stays on, the
  pointer steering it from anywhere on the screen (beyond the window's edge too), until the next click or key (an
  accelerator's too; Shift, Ctrl and Alt alone do not end it). Where it began, a round grey mark with arrow heads (up and
  down, left and right too when the pages are wider than the view) is drawn over the pages, IE's and Firefox's; its look is
  a choice, XP's reader-mode bitmaps not being ours to copy. Its cursor is the cursor theme's all-scroll (the core cursor
  font's fleur without one). `mupf_autoscroll = 0` in flxp.ini (or `FLXP_MUPF_AUTOSCROLL=0`) turns it off: for a TrackPoint
  whose middle button scrolls in the X server (libinput's button scrolling) and still delivers a click when let go. A middle
  click starts it wherever the focus was (the header's search box, the Contents pane): the view takes the focus.
- **Focus**: the pages have the keyboard focus when a document opens and after a click in them; the Contents pane's tree
  only when it is clicked (F4 shows it and leaves the keys with the pages), the Find box when it is clicked or asked for.
- **Contents** (View > Contents, F4, the cross in its title closes it): the document's outline in a tree on the left, as XP's
  Explorer bar; a click on an entry goes there and selects it, the arrow keys go as they select, and as the pages move the
  entry they are in is selected (Acrobat 7's). Only the tree's +/- buttons and its keys (Left, Right, `*`, `+`, `-`) open
  and close branches: neither a click on an entry (a double click neither) nor following the pages opens one, so a long
  outline stays as it was left. When the entry the pages are in lies in a closed branch, the branch's row is selected and
  Locate in Contents (View, Ctrl+Shift+L, the button left of the cross) opens the way down to the entry and selects it;
  the button is greyed when the entry is the row selected. The branches opened stay open over a reload of the file. The
  splitter beside it sizes it.
- **Find** (Ctrl+F: the toolbar's Find box, under the Longhorn header the header's search box): Return searches from the
  current page on (case does not matter) and shows the first hit; Return again, F3 or Find Next go to the next hit,
  Shift+Return and Shift+F3 back; Escape in the header's box clears the search. Every hit is marked yellow, the one
  shown in the selection colour; the status bar says "Match 2 of 7" or "No matches were found.".
- **Full Screen** (Ctrl+L) shows the pages alone; Escape leaves it. **Document Properties** (Ctrl+D) is the Explorer's Properties
  sheet of the file.

**Markdown** (`.md`, `.markdown`, `.mkd`; `text/markdown`, which lhde's defaults give to mupf; a `README` without an
extension is text and stays with luxpad): `mupf README.md` reads a repository's README as GitHub shows it, without a browser.
md4c (`apps/mupf/vendor/md4c`) converts it with GitHub's extensions (tables, strikethrough, task lists, bare web addresses
as links, `#Heading` without the space; inline HTML such as `<img width="49%">` and `<p>` kept) and MuPDF lays it out as
one tall page as wide as the window, as a browser does, up to GitHub's README column (980 px, centred in a wider
window); a moment (120 ms) after the window's size changes it is laid out again for the new width, the view at the same
place in the file (a drag-resize lays it out once, not at every step; until then the lines are where they were). It is
not a page: white from the window's edge to edge, no frame, no shadow, no grey, no horizontal scroll bar. The zoom makes
the text larger or smaller and lays it out again (Fit Page and Fit Width are 100%); Page Layout and Rotate do not
apply. The look is a choice, no program of the era rendered Markdown: GitHub's README stylesheet
(its spacing and sizes, the headings with their rule under H1 and H2, code in a monospace block on light grey, tables with
borders, a quote with a bar on its left, its link blue) with the body in the theme's UI font (Tahoma under XP, Segoe UI under
Jade where imported), 16 px at 100%. Where it falls short of GitHub: no rounded corners, no striped table rows, a long code
line wraps instead of scrolling, no syntax colours, no pictures from the web (only files beside it: a relative `<img src>` or
`![](...)` is read from the file's directory), task boxes as the characters ☐ and ☑. A front matter block (`---` lines at the
top) is left out. The window's title is the first H1 (else the file's name), the Contents pane the headings H1 to H3 (it
follows the scroll), a link to another `.md` file opens it in the same window (Back returns to where you were; `other.md#part`
to that heading), `#heading` goes to the heading, and a web address goes to xdg-open. Written by an editor beside it, it is
laid out again within a moment, the view where it was, so a text editor and mupf side by side are an editor with a preview.

EPUB, FictionBook, MOBI and MuPDF's other reflowable documents are shown the same way: laid out to the window's width (at
most 980 px at 100%), white without a page around them, scrolled down, a chapter after the other. Having no pages to step
through, Page Up and Page Down (and Left, Right, `,` `.`) scroll them a screen less a line, Home and End (`g`, `G`) go to
the top and the bottom.

**Every document is followed on disk**: written again (by `typst watch in.typ out.pdf`, `latexmk -pvc`, an editor), it is
opened again within a moment (150 ms after the last write), on the same page and at the same place on it, at the same zoom,
the history, the outline's expansion and the search kept; File > Reload (`r`) does the same at once. The pages shown stay
until the new file is in, so it does not flash; a file caught half written is read again three times, 300 ms apart, and
then the status bar says it could not be read, the old pages staying until the next write.

**Typst and LaTeX sources**: `mupf paper.typ` runs `typst watch paper.typ` itself (typst found on PATH when mupf runs; without
it the status bar says so) into `~/.local/state/lhde/mupf-PID-N/paper.pdf` (N the tab's number), shows that PDF and opens it again after every
compile that succeeds, so a text editor and mupf beside it are a writing environment: a save is on screen about 0.2 s later
for a few pages. A compile that fails shows typst's diagnostics in a pane under the pages (the message, the file, line and
column, the line with a caret under the place) and says so in the status bar ("typst: compiled with errors (the last good
document is shown)"); the last good PDF stays until the next compile that succeeds closes the pane. `mupf paper.tex` does the
same with `latexmk -pvc -pdf` (run in the source's directory, `-view=none`, TeX in nonstop mode with `-halt-on-error`; the pane
shows TeX's `!` lines with their `l.N` context), a few seconds a compile. The window's title and the header's first segment
are the source's name. The compiler ends when mupf exits, closes the file or opens another one, and its directory is
removed with it (one left by a mupf that was killed is removed the next time a source is shown). `text/x-typst` is
mupf's by lhde's defaults (it is in no role); `.tex` stays with the editor (mupf does not claim it: a claimant would win
over the editor that `text/plain` has where nothing names `text/x-tex`), so `mupf paper.tex` is typed.

**Tabs**: several documents in one window, a tab each, in the idiom of IE7 and Firefox on XP. `mupf a.pdf b.pdf` opens both,
the first shown; File > Open in New Tab (Ctrl+T, or the tab bar's `+` button, or a double click on the empty part of the
row) opens the Open dialog into a new tab; files dropped on the window open the first in the tab shown and the others in
tabs of their own. Each tab is a document of its own with its own MuPDF thread, page layout and zoom, place, history (Back
and Forward), search and Contents pane (the pane shows the tab's; its branches stay as they were left), and the window's
title, the header's crumbs, the status bar and the compiler's pane are the tab's shown. A tab not shown does nothing: its
document is opened, and its pages drawn, when it is first shown, and the pages kept drawn are the window's 64 MB across
the tabs, a tab in the background losing its own first. Ctrl+Tab and Ctrl+Shift+Tab (Ctrl+Page Down and Page Up) go to
the next and previous tab, Alt+1 .. Alt+8 to that tab and Alt+9 to the last (Firefox's on Linux: Ctrl+digits are the zoom
and the layouts here); Ctrl+W, Ctrl+F4, the close button on the active tab or a middle click on a tab close it (the next
tab to the right shown), the last tab's closing closes its document and leaves the window. The tab bar is hidden with
one tab (IE7's) unless flxp.ini says `mupf_tabs = always`. Under the XP themes it lies under the toolbar and is Firefox 4's
on XP as lhde's Firefox has it (share/firefox/userChrome.css.in, the xp section): a 26-row row, the tabs 100 to 250 px wide
from the style's Tab.TABITEM (classic: Windows' tab control), the selected one 24 rows and joined to the pages, the others
21; under the Longhorn header it lies under the menu band and is lhde's Firefox's Longhorn navigation (its longhorn section):
23-row glossy tabs with 2 px corners, at most 200 px, the selected one near white, over the caption's colour, the 2-row
line the content starts below. The close button's cross and the `+` are mupf's drawings. `mupf FILE` from the Explorer
opens a window of its own, as before (one window taking the others' files is a later question).

A password-protected document asks for its password (Acrobat 6's Password dialog: "'NAME' is protected. Please enter a
Document Open Password.", again after a wrong one; Cancel leaves the window empty). There is no printing, no text selection
and no bookmarks.
What mupf remembers: `~/.local/state/lhde/mupf.ini` (`[window]` `x`, `y`, `width`, `height`, `maximized`; `[view]` `toolbar`,
`statusbar`, `contents` and `contents_width`, `large_header`, `layout` (0 Single Page .. 3 Continuous - Facing), `cover`, `zoom_mode` (0 a zoom,
1 Fit Page, 2 Fit Width, 3 mupdf's fit height) and `zoom` in thousandths), written when it exits (an `autoscroll` key there, which
one build wrote, is not read and is dropped). `mupf.desktop` (installed with it) claims what MuPDF
opens and Typst sources, lhde's defaults give it PDF, XPS, EPUB, Markdown and Typst, and it is the first choice of the document viewer's role. `MUPF_TRACE=1`
prints what it opens, draws and shows on stdout (`opened 2 pages PDF 1.4`, `rendered 1 816x1056 of 816x1056 at 100%`,
`shown 1:X,Y,WxH ...`, `view X Y W H` (the view in root coordinates), `scroll SX SY PW PH` (where the view is in the
plane of the pages, and the plane's size), `flow W`, `reflow W` and `relaid N pages W` (a reflowable document laid out W
points wide), `autoscroll on X,Y`, `autoscroll sticky`, `autoscroll step TICK DX,DY SX,SY` (a step: GetTickCount's milliseconds, the pixels scrolled, where the view is), `autoscroll off X,Y`, `tocentry INDEX LEVEL PAGE Y TITLE` (the outline's places, in points), `linkrect PAGE X0 Y0 X1 Y1
TARGET` (a page's links), `watch DIR` and `reload FILE` (a document followed and read again), `restored SX,SY page N` (where a
reload or a jump to another file put the view), `key C` (one of mupdf's keys), `compile PROGRAM PDF`, `compiled SUMMARY`,
`compile failed SUMMARY`, `compiler ended SUMMARY` (a source's compiler), `status MESSAGE|Page 1 of 2|100%`, `pagenav PREVX PREVY TEXTX TEXTY NEXTX NEXTY` (the status bar's
arrows and number, from the window's top left), `pagenav next`, `page edit`, `tocitem INDEX X Y TITLE`, `toc follows INDEX
TITLE` (`toc follows INDEX TITLE (shown INDEX TITLE)` when a branch above it is closed), `toc expanded TITLE`, `toc
collapsed TITLE`, `toc located INDEX TITLE`, `locate on` / `off` (Locate in Contents has somewhere to go), `locatebutton X
Y`, `layoutbar X,Y[*][-] ...` (the status bar's five layout buttons from the window's top left, `*` pressed, `-` greyed),
`layoutbar press N`, `tabbar N rows`, `tabs 1 X,Y [active] LABEL [close X,Y] | 2 ... | new X,Y` (the tab bar's tabs, their
middles in root coordinates, the active one's close button, the new tab button), `tab N of M LABEL` (a tab shown), `tab
closed N, M left`, `tabbar new`, `tabbar close N`, `header N rows`, `rebar N rows`, `large header on`, `find box header`, `crumbs A > B > Page 1 of 2`, `header go KEY`),
for scripts.

## File types and programs (lhde-mime)

Which program opens a file comes from the freedesktop files every program reads (docs/SETTINGS.md "Associations" has the
order): your choices for one type in `~/.config/mimeapps.list` beat your default programs by role (the text editor, the image
viewer, ...: "Default programs" below), which beat lhde's defaults (`lhde-mimeapps.list`: folders open in flxp, text in
luxpad), which beat the distribution's; a type nobody sets a default for opens with its first claimant, the first program
whose desktop file names it (`MimeType=`). That last rule is how a music player ends up opening folders: deadbeef's desktop
file claims `inode/directory`, update-desktop-database lists it first in `/usr/share/applications/mimeinfo.cache`, and without
a default Firefox's "Open containing folder" (GIO) and xdg-open run it. In an lhde session (lhde-session sets
`XDG_CURRENT_DESKTOP=lhde`) lhde's `inode/directory=flxp.desktop` is the default; outside one, or to override it, set your own.

`lhde-mime` (tools/, installed to `$PREFIX/bin`) shows and sets all of it; it reads the same files with the environment's
`XDG_*` variables, as the programs do:

- `lhde-mime explain FILE|TYPE`: the type and how it was found (a glob and its weight, magic and its priority, a directory),
  its parent types, every file that names it or a parent (with the line and the layer: your choice, lhde, the distribution),
  the claimants with the directory that lists them, what Removed Associations took out, and what xdg-open, GIO (Firefox, GTK
  programs) and flxp would run, and why: "xdg-open would run: deadbeef.desktop because /usr/share/applications/mimeinfo.cache
  lists it first and nothing sets a default".
- `lhde-mime list` (by type: the default, its layer and the claimants), `--programs` (each desktop file: the types it claims and
  those it is the default of), `--defaults` (only the types something sets), `--user` (what your own files set, with the line).
- `lhde-mime default TYPE APP` (`lhde-mime default inode/directory flxp.desktop`) writes your choice to `~/.config/mimeapps.list`
  the way flxp's Open With does (the default, and the program first among the added associations); `lhde-mime reset TYPE` takes
  your lines for the type out again, so lhde's or the distribution's default applies.
- `lhde-mime roles`: the default programs by role: each role's types (how many, the first), its program and why (your choice,
  lhde's default, none installed), the installed programs it offers; the terminal. `lhde-mime role editor` prints one role's
  choice, `lhde-mime role editor gedit` sets it (`settings.ini [programs] editor = gedit.desktop`) and applies the roles,
  `lhde-mime role editor none` leaves the text types to your other files ("Use my current text editor"), `lhde-mime role editor
  -` gives lhde's default back; `lhde-mime roles apply` writes the role file from the settings (lhde-session does at start).
- `lhde-mime check`: programs claiming types they are unlikely to handle (a player claiming folders, a non-browser claiming web
  links, catch-all claims such as `application/octet-stream`), the verdicts that follow from them, defaults naming desktop files
  that no longer exist, a key twice in one group, `mimeinfo.cache` files that miss or invent claims (GIO and xdg-open see only
  the cache: a desktop file in `~/.local/share/applications` claims nothing for them until `update-desktop-database
  ~/.local/share/applications`), legacy `defaults.list` files, lhde's defaults not read (`XDG_CURRENT_DESKTOP` without lhde), a
  role's program that is not installed, and a role file that does not say what the roles say.

flxp, GIO and xdg-open differ in two places, both shown by explain: flxp reads the claims from the desktop files themselves
(GIO and xdg-open from `mimeinfo.cache`), and xdg-open looks up only the exact type (no parent types, no Removed
Associations).

The same in the Explorer: **Tools > Folder Options > File Types** (or `flxp --folder-options=filetypes`, XP's
`Options_RunDLL 2`) is XP's page: "Registered file types", one row per extension with its type's name and icon (every
`*.EXT` glob of shared-mime-info; a few thousand, in a virtual list: type the first letters to jump); New makes an extension
of your own (Create New Extension: the extension and its type, written to
`~/.local/share/mime/packages/lhde-extensions.xml` and compiled by update-mime-database) and Delete removes one of yours (the
distribution's cannot be). "Details for 'TXT' extension": Opens with the program and its icon, Change... (the Open With
dialog: your choice goes to `~/.config/mimeapps.list` at once, as XP's did), a line XP did not have, **Set by**: your choice,
lhde, another desktop's defaults, the distribution, or nothing (the first claimant), with the file; then XP's sentence and
Advanced: Edit File Type, the default program's actions (its command, bold, then its desktop file's `Actions=`); New..., Edit...,
Remove and Set Default change them in a copy of the program's desktop file in `~/.local/share/applications` (marked
`X-Lhde-Override=true`; a desktop file of your own there is not touched). When you changed something for the type (a choice in
`mimeapps.list`, such a copy) the button is Restore, which takes both back. Change Icon, XP's three check boxes, Browse... and
Use DDE in New Action are shown greyed: the freedesktop files have nothing they would set. A type a role sets says so in Set by
("your editor role (luxpad)"); Change... still sets that one type, over the role. **Default Programs...** (left of New) opens
Default Programs at the selected type's role.

**Default programs.** One program per kind of file instead of one per type: the text editor opens every text type (`text/plain`
and all the types shared-mime-info puts under it: C, Python, logs, XML, JSON, ...), the image viewer every picture but drawings,
the document viewer PDF, PostScript and DjVu, and so on for the web browser, e-mail, music, video, archives and folders
(docs/SETTINGS.md "Default programs" has the roles and their types). **Default Programs** (`flxp --default-programs`; All Programs'
first item, XP's Set Program Access and Defaults; Folder Options' File Types, Default Programs...) is XP's page one activity at a
time: the activities on the left; on the right the question ("Choose a default text editor:"), "Use my current text editor"
(lhde leaves the text types alone) and the installed programs that open such files, lhde's default marked, and how many types
the role opens. OK or Apply writes `settings.ini [programs]` and the role file at once; switching the editor is one click. A
role without a choice takes lhde's (luxpad for text, flxp for folders, the first installed of a list of known viewers and
players for the others; nothing while none is installed). From a terminal: `lhde-mime roles`, `lhde-mime role ROLE APP`.

## Firefox (lhde-firefox)

`tools/lhde-firefox` gives Firefox's own chrome the theme's look through a userChrome.css. A Longhorn theme
(`Explorer.chrome = longhorn`) has three looks (`--look longhorn|ff4|explorer`); `generate` and `install` pick the Longhorn
navigation for a theme with glass (aero4074, aero5048, aero5112, aerovision), unless luxwm says the running session has no
compositor (`_LHWM_COMPOSITED` 0, asked only for the session's own theme), and Firefox 4's look for the others (Jade 4074,
Slate, Basic).

**The Longhorn navigation** (`longhorn`) is the Longhorn browser of the 2004 concepts: a glass window, a big round Back
button at the left with a small Forward tucked against it, the page's title over the address, which takes the width, a
small round refresh button after it, the favourites star at the right, and document tabs below that band, the page under
them. The travel pair is flxp's, the one of its Medium and Large Longhorn headers (`flxp/shell/ui/lhheader.cpp`), at its
own size and measured against a Large-header flxp in the lab: luxwm's caption keeps the title (Firefox's window title is
the page's), then the band with the style's `TravelBack` (38 x 54 at x 2, its disc 30 px) and `TravelFwd` (27 x 54 right
after it, at its `ANIMATIONBUTTONRECT`'s left, its disc 19 px) from the band's first row, both discs centred on row 21, in
the same rows and columns as flxp's. The band is 44 rows: the pair's button part, down to the first row of its history
drop-down (`CUSTOMSPLITRECT`; flxp's Large header shows the art's whole 54 and 32 empty rows below them), since Firefox
opens the history menu on a right-click or a held click; held over the button the hot picture shows the top of its
drop-down's frame at the band's foot. The address and the style's small star (`SmallFavorites`, the Large header's, on
the bookmarks menu button, 4 px from the right edge) are centred on the discs' row, as the concept has them, where flxp's
Large header puts the title and the crumbs and has the star at its foot. Vista's TravelBand halves stand in under 5048
and 5112, drawn orbs on flxp's cells for its drawn pair without a style. From the concept come the shapes and the colour
relations: the address a shallow recessed field (21 rows, 3 px corners, a dark top edge with a soft shade under it), the
tabs 23 rows high, square-shouldered, a dark outer and a light inner edge, a glossy fill lighter in its upper half, the
selected one near white and the others the glass lightened, dark grey text, side by side from the window's left edge;
their fills are translucent over the theme's glass rather than the concept's peach colours. Choices: no search box (the
address searches as well; Firefox's Settings > Search puts it back, drawn as the address field), the other toolbar
buttons and Firefox's menu button small between refresh and the star, the tabs' text in flxp's breadcrumb face and size,
16 px favicons. Under a glass theme the band and the tab row are luxwm's glass: Firefox's window is ARGB and transparent
there, and luxwm extends its glass 69 rows into it (settings.ini `[extend_frame] firefox`: the band's 44, the tabs' 23 and
the 2 rows of luxwm's inner edge lines, which run under the tabs and on down the sides, the outline the page sits in, as
on flxp). The menu bar (Alt, or View > Toolbars) is flxp's menu band between the band and the tabs; it pushes the tabs
below the glass, where they get the caption's colour behind them, since the extension is fixed. Without a compositor the
same file is Firefox 4's look (its sections are inside `@media (-moz-gtk-csd-transparency-available)` and its negation).
Asked for under a theme without glass, the band and the tabs lie on luxwm's caption continued (its last row stretched as
luxwm stretches the caption), as flxp's header shows it without composition.

**Firefox 4's look** (`ff4`) is Firefox 4 as it was on Windows 7, drawn with its own pictures (`share/firefox/ff4`: its tab,
toolbar icons, close and new-tab buttons, reload and stop; Mozilla's, docs/LICENSING.md) and the colours and gradients of
its theme: the menu bar and the tabs on the frame below luxwm's caption, the selected tab white and joined to the light
blue navigation bar (the style's button face under Slate, a choice), Back and Forward as Firefox 4's keyhole, the address
with reload and stop at its end, the search box at the right, the toolbar buttons in Firefox 4's glassy frames, the menu
bar's items on a half-white strip. Under a glass theme with a compositor the tabs sit on luxwm's glass, as Firefox 4's did
on Aero (the menu bar, shown, takes the glass and pushes them onto the caption's colour); without glass those rows continue
the caption luxwm draws, so the seam does not show.

**The Explorer band** (`explorer`) is the first look: flxp's Medium header band below luxwm's caption (the style's
`Navbar::Rebar` picture, opaque, the style's travel buttons, the address on the breadcrumb's row, the tabs on a flat row
below, flxp's menu band).

The XP and classic themes get Firefox 4's look on XP in the theme's parts: the menu bar a plain row in the button-face
colour with the rebar's etched line under it (flxp's menu band under Luna), the tabs on a button-face row as the style's tab
items (Luna's rounded ones with their orange line; classic: Windows' tab control), the selected one joined to the
navigation toolbar below, that toolbar light at the top and button face at the bottom, the style's toolbar button frames,
and Firefox 4's round Back button with Forward against it (taste: Firefox 4's own, not XP's). Tahoma or Segoe UI come from
the theme's font directory. Which parts are measured against flxp, which are taken from the concept and which are taste is
said in the template, `share/firefox/userChrome.css.in`. Menus, context menus and popups are GTK's and keep its theme.

In every look the navigation bar keeps one order whatever its layout holds: Back, Forward, the address, reload and stop,
the search box where there is one, then everything else at the right: the other buttons in the layout's order, downloads,
the account, the extensions' own buttons (pinned ones such as uBlock Origin's), the extensions menu, Firefox's menu button
(and under the Longhorn navigation the star last). It is flex order on the toolbar's items, not a layout of its own, so a
button pinned or dragged anywhere in the bar lands in that group. Firefox's Customize Toolbar (right-click a toolbar, or
View > Toolbars > Customize) works as usual: while it is open the look's layout steps aside (the colours and the glass
stay), the palette and the drop targets are Firefox's own, and the look comes back with Done; what was moved keeps its
place in the layout, ordered as above.

The window frame and caption are luxwm's in every look, with its window buttons, its shadow and its glass, the same as the
other windows'. Firefox 4 drew the tabs into its own title bar on Vista and 7; here Firefox does not. With
`browser.tabs.inTitlebar = 1` (and client-side decorations, `MOZ_GTK_TITLEBAR_DECORATION=client`) Firefox asks for no frame,
luxwm draws none, and Firefox puts GTK's round window buttons at the right of the tab row: no caption, no glass, no frame
shadow, buttons that are not the theme's; luxwm's frame with its glass extended under the tabs gives Firefox 4's Aero look
with the real caption. `install` sets `browser.tabs.inTitlebar = 0`.

    lhde-firefox install                     the current theme into the default profile (Firefox closed)
    lhde-firefox install jade4074 --profile ~/.config/mozilla/firefox/xxxx.default-release
    lhde-firefox install --look ff4          a Longhorn theme with Firefox 4's look (explorer: flxp's header band)
    lhde-firefox remove                      undo it
    lhde-firefox generate [THEME] [--look longhorn|ff4|explorer] [-o FILE]
                                             only the CSS (stdout, or FILE with the pictures in lhde-art/ beside it)
    lhde-firefox profiles                    the profiles profiles.ini lists ($XDG_CONFIG_HOME/mozilla/firefox, ~/.mozilla/firefox)

`install` refuses a profile that is in use (its `.parentlock` is held, or its `lock` names a live process): close Firefox
first. It writes `chrome/userChrome.css` (a userChrome.css of your own is kept as `userChrome.css.lhde-backup` and put back
by `remove`) and `chrome/lhde-art/`: Firefox 4's pictures copied from `share/firefox/ff4` into `lhde-art/ff4/`, and the
parts rendered from your visual style by ut-dump, since Firefox cannot read a .msstyles (the caption's last row; Back,
Forward, the small star and the menu band of the Longhorn navigation; for `--look explorer` and the XP themes the band, the travel
buttons, the menu band, the tabs and the toolbar button frames).
Fonts stay in the Windows tree and are referenced by `file://` URL. Without the Windows tree (or with only the free ReactOS
import) the CSS uses colours and Firefox 4's pictures alone. Into `user.js`, in a marked block that `remove` takes out again:
`toolkit.legacyUserProfileCustomizations.stylesheets = true` (Firefox reads userChrome.css),
`browser.tabs.inTitlebar = 0` (luxwm draws the frame and caption), `browser.uidensity = 1` (compact),
`browser.theme.toolbar-theme = 1` (light chrome whatever GTK's theme), `browser.compactmode.show = true`,
`sidebar.revamp = false`, `sidebar.verticalTabs = false`, `browser.search.widget.removeAfterDaysUnused = 36500`, and under a
glass theme `mozilla.widget.use-argb-visuals = true` (the window can be transparent where the glass shows). Under a glass
theme `install` also writes `[extend_frame] firefox` into settings.ini, `0 0 69 0` for the Longhorn navigation (the band's
44 rows, the tabs' 23, luxwm's 2 lines) and `0 0 28 0` for Firefox 4's look (its tab row): the glass ends where the opaque
rows begin, so luxwm's inner edge lines outline them (an opaque row inside the extension has no edge at the sides). It
takes the key out again for a theme without glass and on `remove`. Once, into `prefs.js` (kept as
`prefs.js.lhde-backup`), the look's widget is placed in the navigation bar (the
search box after the address; for the Longhorn navigation the bookmarks menu button, its star) and the bookmarks toolbar set
to hidden unless shown; both are ordinary toolbar settings afterwards (Customize moves or removes them, and `install`
does not place a widget again that is anywhere already), and `remove` leaves them. In a profile Firefox has not saved a
layout in yet, a new never-started one too, the layout is written as of the installed Firefox's layout version (read from
its `omni.ja`), so that Firefox's first start keeps it rather than migrating it as an old one. It goes into `prefs.js` and
not `user.js` on purpose: `user.js` is applied at every start and would undo what the user customizes.

Firefox reads userChrome.css at start only, and nothing runs `lhde-firefox` on a theme switch yet: run `install` again after
switching (the place for that hook is luxshell's `lh-theme` handler in runtime.lua, which sees every `_LH_THEME` change).
After a switch from a glass theme to one without, until then, the tab row shows the blurred desktop instead of the frame.

## Start menu, taskbar autohide, sidebar modes (luxshell, docs/SHELL-DESIGN.md 6.4, 7.3, 13)

**Start menu.** The Start button and the Super key (luxwm sends the root client message `_LHSHELL_START` when Super is pressed
and released alone; the Mod4 bindings keep working, unbound Super+key combinations are swallowed while Super is held; `Super_L
none` in `~/.config/lhde/keys` turns it off) open flxp's XP start panel, drawn from the visual style's StartPanel parts (and
at their sizes: ReactOS's styles make it 357 px wide); under Windows Classic it is XP's unthemed panel in the system colours
(the user name on the active caption's gradient, the menu colour, etched separators, a dialog frame, the All Programs menus
as XP's classic menu bands), and a part a style leaves out is drawn that way too. With the Avalon taskbar luxshell runs
`flxp-startmenu` (flxp-taskbar's panel without the bar) and forwards both to it; with the classic bar flxp-taskbar answers itself.
See "Start menu: flxp's start panel everywhere" below. Longhorn's Avalon shell never had a start menu of its own, so luxshell
draws none.

**Context menus** (Longhorn 4074's Avalon menus, sources in docs/SHELL-DESIGN.md 16). All three are drawn in the 4074
Avalon menu look (white, 1 px grey frame with a drop shadow, 19 px rows, the theme's highlight: Slate's tan `#EDB078`, Jade's
light blue) and open where you click, flipped to the left / upwards where they would not fit, as Windows does.
- **Sidebar menu**: right-click an empty part of the sidebar, or click the *Options* glyph (▾) at its top right (the menu opens
  under it). *Minimize bar* (the sidebar into the taskbar; *Restore bar* when minimized), *Properties* (the settings flyout,
  next to the sidebar), then luxshell's own *Lock the Sidebar* (`[sidebar] locked = 1`: the width sizer no longer drags) and
  *Stacking* ▸ *Top (above the windows)* / *Bottom (part of the desktop)* (the same as Super+s); then 4074's parts list: every
  module 4074 had, checked when it is in the sidebar. Ours are *Classic Tray* (the notification area tile), *Notification
  History*, *Quick Launch*, *Power (Transient)* and *Clock*: clicking one adds or removes that tile (remembered in
  `~/.local/state/lhde/luxshell-state.ini [sidebar] tiles`); the others (Basket, Contacts, News Feed, People nearby, Search,
  Slide Show, Sync, Web Host Tile) are greyed: not implemented. The parts list works in the `full` mode (greyed in `pinned`).
- **Tile menu**: right-click a tile; a tile without a flyout (the tray tile) also opens it with a click on its arrow at the
  top right. First the tile's own items (clock: *Clock layout* ▸, *Pinned to the bottom (4074)*), then 4074's: *Auto Size*
  (checked and greyed: our tiles always size to their content), *Move Up* / *Move Down* (greyed at the ends of the list and for
  pinned tiles), *&lt;Name&gt; Tile Properties* (clock: a flyout with the layouts and the pinned switch; power: the power flyout;
  tray: greyed, it has none), *Remove &lt;Name&gt; Tile* (not on pinned tiles, as in 4074; the sidebar menu brings it back).

**Volume, brightness, touchpad** (docs/SHELL-DESIGN.md 8.6) are tray icons of luxshell's: in the Classic Tray tile after the
programs' tray icons, and after them in the minimized sidebar's taskbar view. They read and set the hardware through
liblhde's layer, which `lhde-hw` shows from a shell (`lhde-hw describe` names what it uses). *Volume*: the default output's
level, on Linux through PipeWire (`wpctl`), PulseAudio (`pactl`) or ALSA (`amixer`), whichever is installed and answers, on
FreeBSD the OSS mixer of `hw.snd.default_unit` (`LHDE_HW_VOLUME=pactl` picks one); a click opens XP's small volume popup (the
trackbar and *Mute*), the mouse wheel over the icon changes it in 2 % steps, a middle click mutes; the tooltip says "Volume:
40%", or what is missing or failing. *Brightness*: the backlight in `/sys/class/backlight` (written directly when the file is
writable for you, the `video` group on many systems, else with `brightnessctl`) or FreeBSD's `/dev/backlight` (the `video`
group); the same popup, 5 % steps; not shown without a backlight. *Touchpad*: a click turns the touchpad off and on
(`xinput`); not shown without one. They go and come with the Classic Tray tile. With the classic taskbar
(flxp-taskbar holds the tray) they stay in the sidebar's Classic Tray tile, alone.
- **Taskbar menu** (Avalon taskbar): right-click an empty part. 4074's items: *Minimize bar* / *Restore bar* (the sidebar),
  *Properties* (the settings flyout: theme list, Save as..., composition, taskbar kind and autohide, start menu, sidebar
  mode and stacking, wallpaper), *Task Manager* (the first of xfce4-taskmanager, lxtask, gnome-system-monitor,
  mate-system-monitor, qps, else `xterm -e top`), *Show Desktop* / *Hide Desktop* (`_NET_SHOWING_DESKTOP`), *Cascade*, *Tile
  Vertically* (side by side), *Tile Horizontally* (one above the other; more than three windows go into a grid; greyed with no
  windows); then luxshell's *Auto-hide the taskbar* and *Sidebar* ▸ *Full* / *Minimized* / *Pinned tiles only*.
- **Keys** while a menu is open: Up/Down (Home/End) move, Right or Return opens a submenu, Left or Esc closes a submenu, Esc
  closes the menu, Return/space activates. The underlined letter (mnemonic) activates its item directly (opens its submenu);
  when several items share it, the key cycles through them; a letter that is nobody's mnemonic jumps to the next item starting
  with it. A click outside any of luxshell's surfaces (or on another of its surfaces) closes the menu and acts where it was made
  ("Menus and clicks" below). The 4074 menus drew no
  underlines; ours always do.

**Autohide** (Avalon behaviour): the bar slides out (100 ms) as soon as the pointer is off it and no start menu, menu or
flyout of the shell is open, leaving a 2 px sliver; touching the bottom edge brings it back. The strut is the sliver, so
maximised windows use the full height. **Sidebar modes:** `full` (the whole sidebar), `minimized` (hidden: the sidebar goes; the
tray icons and the clock move into the taskbar's right end next to the toggle button, the taskbar runs the full width; the
round toggle button at the right end and Super+h flip full/pinned ⇄ minimized, as the toggle in 4074), `pinned` (only the bottom block with the
tray and the clock, glass behind it; it reserves a bottom strut of its height over the sidebar's columns, so maximised
windows get the full width above it). `pinned` + autohide is the minimal mode: only the clock and the tray icons stay.
Mode changes are instant, as in 4074 (no slide of either bar); `[sidebar] animate = 1` (Display Properties' Shell tab, *Slide
the sidebar and the taskbar*) slides the sidebar in 400 ms with the taskbar's end following it. A minimized sidebar comes back
in the mode it was minimized from, also after a restart; `_NET_WORKAREA` follows (1280x800 lab: full 1130x770, minimized 1280x770, pinned 1280x662,
autohide makes the 770s 798; these are the `top` numbers). **Stacking** (`[sidebar] stacking`, Super+s, settings flyout
*Sidebar*): the sidebar takes a lot of room, so it can live **under the windows like part of the desktop** and come **on top**
with one key when you want to look at it.
- `bottom` ("Sidebar under windows (desktop)"): the sidebar window carries `_NET_WM_STATE_BELOW` (luxwm keeps BELOW docks under
  all clients) and reserves **no strut**, so windows dragged over it cover it and maximised windows take the full width
  (`_NET_WORKAREA` 1280x770 on the lab, the taskbar's strut only). The Avalon taskbar runs the full width over it, above it in the
  stack, and the sidebar ends at the taskbar's top (the 4015 look; it follows autohide). Pinned: the block sits above the
  full-width taskbar, under the windows, no strut. Minimized: as always (no sidebar, the tiles in the taskbar). Since the
  sidebar's clock can be covered by windows, the taskbar shows the time at its right end as well (the clock tile's taskbar
  view, as 4074's taskbar shows it when the sidebar has no clock on screen).
- `top` (default, "Sidebar on top of windows"): the sidebar is above the windows (`_NET_WM_STATE_ABOVE`, like the taskbar),
  runs the full height and is above the taskbar at the corner, which is shortened by its width (4074); its strut keeps maximised
  windows clear (full 1099x770 with a 181 px sidebar, pinned 1280x662).
- **Super+s** toggles between the two **instantly**: no animation or fade; the sidebar's window state, strut, geometry and place
  in the stack and the taskbar's width change in one callback, each bar repainted as soon as it is placed, so neither is ever
  blank on the way (as with Super+h). Windows are not moved; luxwm refits maximised
  windows to the new work area as for any strut change (in the same composited frame on the lab). The key is luxwm's default
  `Mod4+s shell sidebar-stacking toggle` (added to a user keys file where Mod4+s is unbound); luxshell takes
  `sidebar-stacking toggle|top|bottom` on `_LHSHELL_COMMAND` (e.g. `xprop -root -f _LHSHELL_COMMAND 8u -set _LHSHELL_COMMAND
  "sidebar-stacking top"`), saves `[sidebar] stacking` and applies it; a change by another writer (`_LH_SETTINGS_CHANGED`) applies
  the same way.
- With the classic taskbar and `[sidebar] with_classic = 1` the sidebar still ends above the classic bar, under or over the
  windows by the same rule (`bottom`: below, no strut; `top`: above, with its strut).
- The maximised-mode black layers are unchanged (in `bottom` the maximised window simply covers the sidebar).

**Resizing the bars.** The sidebar's left edge is its `SidebarSizer` (2 px in Aero, where it is invisible over the glass
edge; 6 px in Slate, the light edge you see): the pointer turns into a left-right arrow, drag it to make the sidebar 100 to
600 px wide (Longhorn's `Sidebar\Width` limits; default 150). The taskbar's top edge (3 px, up-down arrow) sets its rows: drag
up for 2 or 3 rows (30 px each), down for fewer. Both resize live: the struts and `_NET_WORKAREA` follow (maximised windows
refit), the taskbar yields to the sidebar, tiles reflow; the new size is saved when you let go.

**Clock tile.** Right-click the clock (or any tile) for its menu (see "Context menus" above); *Clock Tile Properties* shows the
same choices in a flyout. *Clock layout* picks one of the 4074 views: Analog and time (the default), Analog and digital time,
Digital time and date, Digital time, weekday and date, Small clock and calendar, Calendar (a month grid). *Pinned to the bottom
(4074)* switches between 4074's pinned clock at the bottom of the bar (80 px face) and 4051's clock as an ordinary tile in the list
(96 px face, larger time line); unpinned, *Move Up* / *Move Down* place it (and any other tile) in the list, which is remembered.
Each pack has its default (pinned in `4074-aero`, `4074-slate` and `5112-aero`, a tile in `4051-slate`); your choice holds for the pack you made it in.
Unpinned, the face follows the bar width as in 4051 (the tile's width less 32, up to the native 260 px) and the tile grows and
shrinks with it; pinned, it stays 80 px at any width. The face is 4074's layered clock (face, hands, hub and glass images from
imageres.dll on their original pivots); the second hand ticks once a second. It follows the theme's visual style: the light grey
set under Slate (and Luna, Classic and the other non-Longhorn styles), the dark-blue set that 4074 drew with the DWM under Jade and
Aero (jade4074, aero4074, aerovision, the 5048/5112 Aero and Basic themes), and under a Plex style the light set of the Plex
builds (4042's art when it is imported, else the same 4074 images). A pack can override it with the key `clock_face = "light"`,
`"dwm"` or `"plex"`.

**Calendar flyout.** A click on the clock opens 4074's clock flyout: the clock at full size with the digital time under it,
and the month calendar with that month's photo, today on a tan box, the days of the neighbouring months in grey and the week
starting on the locale's first weekday. Point at the calendar and the ◀ ▶ buttons fade in; they step a month (another
year shows in the title). It opens at the clock and covers the bar's bottom, as in 4074, and closes on Escape, a click outside
it, or another click on the clock; it always opens on today's month. The tile's time line and the weekday and month names
follow `LC_TIME` (24-hour time where the locale has it); the flyout's large time is 4074's fixed `h:mm AM/PM`.

**Compositor rule.** The compositor follows the theme: switching to a theme with `composition = 0` (Slate, Jade, Luna, the
classic and ReactOS themes, basic5048/5112) stops the picom of this display (only a process named `picom` whose environment has
the same `DISPLAY`), and switching to an `auto` or `1` theme (aero4074, aerovision, aero5048, aero5112) starts one if no
compositor runs. luxwm follows the compositor (glass frames with it, the theme's classic frames without), so the whole desktop
changes look together. The settings flyout's *Composition* group overrides this: *Always on* / *Always off*; *Follow the theme*
is the default. The switch is the theme key `Glass.composition` like the taskbar (see "Per-theme taskbar, composition" below).
The rule is applied at startup too: 1.5 s after luxshell starts it stops the picom of its display when the theme says off and
starts one for a glass theme when none runs (log `luxshell: compositor at startup: ...`). `lhde-session` decides with the same
rule whether to start picom at all (`lhcomp_wanted` in `lhwall.sh`), so a classic session shows no flash of glass; `LHDE_PICOM=0`
/ `LHDE_PICOM=1` force it off / on for the whole session, luxshell included (`LHSHELL_COMPOSITION=0|1|auto` forces luxshell
for one run; the flyout can still change it). A picom you start by hand (`lhde-session picom on`) stays until the next theme change
or luxshell start. The picom command is `[commands] picom` in settings.ini, else `$LHSHELL_PICOM_CMD`, else `picom --config
<session dir>/picom-glass.conf --backend glx`; on an Xvfb display, which needs xrender, start luxshell with
`LHSHELL_PICOM_CMD="picom --config session/picom-glass.conf --backend xrender --blur-method gaussian --blur-size 5 --blur-deviation 1.2"`.
picom's output goes to `$XDG_RUNTIME_DIR/luxshell-picom<N>.log` (`<N>`: the display without its colon).

**Classic taskbar instead of the Avalon one** (docs/SHELL-DESIGN.md). The taskbar kind, the theme key `Shell.taskbar` (below),
picks the bottom bar: `avalon` (luxshell's taskbar), `classic` (flxp's XP-style `flxp-taskbar`, which luxshell starts and stops)
or `none`. Switch live from the settings flyout (*Taskbar*: Longhorn (Avalon) taskbar / Classic taskbar (flxp) / No taskbar) or
from a terminal with `lhde-session taskbar avalon|classic|classic+sidebar|none` (the root command `_LHSHELL_COMMAND` =
`taskbar KIND`, plus `sidebar-with-classic 0|1` for `classic` / `classic+sidebar`, to the running luxshell, which saves it in the
current theme's current layer; with no luxshell on the display the script sets the theme key itself, `lhde-theme set-key`). The
settings flyout can also be opened from a terminal (the classic bar has no way to it):
`xprop -root -f _LHSHELL_COMMAND 8u -set _LHSHELL_COMMAND settings`. In `classic`:
- luxshell has no taskbar surface, no taskbar strut and no `_NET_WM_ICON_GEOMETRY` (flxp-taskbar sets its own); it runs
  `[commands] taskbar` (default `$LHSHELL_TASKBAR_CMD`, else `flxp-taskbar`) with its own DISPLAY and D-Bus session, log in
  `$XDG_RUNTIME_DIR/luxshell-taskbar<N>.log`, and stops exactly that process (its pid, checked against the display) when you
  switch away or luxshell exits. flxp-taskbar follows the session theme by itself (`_LH_THEME`).
- No sidebar (default, `[sidebar] with_classic = 0`): the sidebar is unmapped with no strut, so windows get the full width;
  the tray and the clock are flxp-taskbar's (`_LHSHELL_CLOCK_VISIBLE` = 0), toasts sit above the classic bar at the right edge,
  Super still works. The sidebar's mode (full / minimized / pinned) is kept, can still be changed in the settings flyout, and
  comes back with the Avalon taskbar.
- `[sidebar] with_classic = 1` (settings flyout *Sidebar*: Also with the classic taskbar; `lhde-session taskbar
  classic+sidebar`): the 4051 layout, the sidebar ends above the classic bar (the bar runs the full width, the sidebar sits on
  it): it reads other docks' bottom struts and follows them live (the bar appearing, going away, changing height).
  `[sidebar] yield_bottom = 0` turns that off. In `avalon` nothing changes (the Avalon taskbar still stops at the sidebar).
- Tray: luxshell hands its tray icons to flxp-taskbar (one tray per display) and hides its notifications tile; when the
  classic bar goes away the tile takes the tray back and the icons return. Any other program that owns
  `_NET_SYSTEM_TRAY_S0` (stalonetray, a panel) is treated the same way.
- Task buttons: a right click opens the window's window menu (luxwm's, through `_GTK_SHOW_WINDOW_MENU`: XP's task button menu;
  for a minimised window Restore is the default item); dragging a button past 4 px moves it to the place of the button under the
  pointer (4074's taskbar). The order holds for the X session (root property `_LHSHELL_TASK_ORDER`, the window ids in order);
  new windows go to the end.
- flxp-taskbar is XP's bar: Quick Launch after the Start button (Show Desktop, then the `.desktop` files of the Quick Launch
  folder, `[quicklaunch] dir`, the same folder as luxshell's Quick Launch tile; drop a file on it to add an entry, right click an
  entry to delete it or open the folder; the taskbar menu's *Toolbars > Quick Launch* hides it, `[taskbar] quicklaunch`), the
  task buttons (a right click: luxwm's window menu with Move and Size), the notification area (the XEmbed icons; XP's chevron
  hides the icons unchanged for an hour while `[taskbar] hide_inactive = 1`, the default; the pointer over an icon shows its
  window name; our Volume, Brightness and Touchpad items: a click opens XP's volume slider with Mute, the brightness slider, or
  turns the touchpad on or off, the wheel steps, a right click has *Open Volume Control* and *Mute*) and the clock. A right click
  on the bar's empty part, the tray or the clock opens XP's taskbar menu: Toolbars, Cascade Windows, Tile Windows Horizontally
  and Vertically, Show the Desktop / Show Open Windows, Task Manager (a process viewer when one is installed), Lock the Taskbar
  (`[taskbar] locked`; unlocked, Quick Launch and the task buttons show XP's grippers) and Properties (Display Properties'
  Shell tab).
- Clock: luxshell publishes the root property `_LHSHELL_CLOCK_VISIBLE` = 1 while a clock tile of its own is on screen, 0
  otherwise (sidebar minimized, clock tile closed); flxp-taskbar hides its clock while it is 1.
- Start menu: see "Start menu: flxp's start panel everywhere" below; in `classic` the classic Start button and Super open
  flxp-taskbar's XP start panel (it is the start-menu provider).
`LHSHELL_TASKBAR=avalon|classic|none` overrides the setting for one luxshell run (not saved).

## Live-editing a theme (`theme-reload.sh`, `theme-watch.sh`)

Edit a theme and see it at once, without restarting luxshell or luxwm:
- `session/theme-reload.sh [DISPLAY]` (default `$DISPLAY`, else `:1`) reloads both: luxshell gets `_LHSHELL_COMMAND reload`, luxwm
  `luxwmc reload-theme` (`build/bin/luxwmc` when luxwmc is not on `PATH`), or, when luxwmc is missing or does not know that command,
  the root ClientMessage `_LHWM_RELOAD` (sent with python3-xlib). A missing luxwm side is reported, not an error.
- `session/theme-watch.sh [DISPLAY]` watches, in every data directory (`lhde-theme dirs --list`: `~/.config/lhde`, the install's
  `share/lhde` or the source tree's `share/`, the Windows tree's index), `themes/*.theme` (with `~/.config/lhde/themes/`),
  `navbar/*.ini`, `frames/*/theme.ini` and `frames/*/nav.ini` (luxnav's tuning; luxnav clients such as navdemo re-read it when
  luxwm announces the reload), `packs/*/shell.lua`, and luxshell's `tiles/*.lua`, and runs `theme-reload.sh` after every save (a
  burst of writes within 0.3 s counts once). It uses `inotifywait` (inotify-tools) when installed, watching the directories so
  editors that replace the file are seen; otherwise it polls the files' mtime and size every second. Ctrl-C stops it. Example:
  `session/theme-watch.sh :2 &`, then edit `share/packs/4074-slate/shell.lua`.

What luxshell's reload does (`runtime.lua`): it resolves the current theme again (liblhde; theme file edits count), reads the
pack's `shell.lua` again even when the directory did not change, applies the theme's fonts again, drops the cached PNGs whose file
changed (mtime or size, so an edited imageres bitmap is read again), and rebuilds the taskbar, sidebar, tiles (`tiles/*.lua` are
read again), flyout chrome, start menu and menus in place on the same windows; the wallpaper, the composition rule and the taskbar
kind follow the theme's record as on a theme switch. The log says `luxshell: reload (...): theme T, pack P, N image(s) re-read, M
ms` (about 40 ms on the lab). A `shell.lua` with an error keeps the running pack (the error is logged). Setting `_LH_THEME` to the
name it already has (`session/lab.sh theme NAME` again, Display Properties' Apply with the same theme) is a reload too. Several
requests within 150 ms make one reload. luxshell's own Lua (`runtime.lua`, `menu.lua`, ...) is not reloaded: restart it for that.

What luxwm's reload does (`luxwmc reload-theme`, the root ClientMessage or property `_LHWM_RELOAD`, or `_LH_THEME` set to the name it
already has): it resolves the current `_LH_THEME` again and loads the frame theme anew from disk, even though the spec did not
change: the frame set's `theme.ini` and PNGs, or the `.msstyles` through wuxtheme (so a number edited in
`share/frames/jade4074/theme.ini`, e.g. `margins = 27 9 9 9`, or a re-saved style shows at once). Every frame is re-placed around
its client with the new margins (the client stays where it is, `_NET_FRAME_EXTENTS` follows), repainted, and
`_LHWM_FRAME_METRICS` / `_LHWM_COMPOSITED` are announced again; the log says `luxwm: theme reloaded (...)`. A theme that no longer
loads (a broken `theme.ini`) keeps the running one. luxwm's C code and `config.h` are not reloaded (`session/lab.sh restart-wm`).

## Settings and your themes (luxshell, SETTINGS.md)

**Where.** luxshell keeps its settings in the desktop-wide `$XDG_CONFIG_HOME/lhde/settings.ini` (default
`~/.config/lhde/settings.ini`, `LHDE_SETTINGS` for another file), which luxwm and the flxp programs share (docs/SETTINGS.md).
luxshell writes every change back in place (other programs' keys, comments and order are kept) and then sends the root
ClientMessage `_LH_SETTINGS_CHANGED`; when another program (flxp's Display Properties, a script) changes the file and sends that
message, luxshell reads it again and applies what changed, live. A hand edit is picked up by sending it yourself, e.g.
`python3 -c 'from Xlib import display,protocol,X; d=display.Display(); r=d.screen().root; r.send_event(protocol.event.ClientMessage(window=r, client_type=d.intern_atom("_LH_SETTINGS_CHANGED"), data=(32,[1,0,0,0,0])), event_mask=X.SubstructureNotifyMask); d.flush()'`,
or by restarting luxshell. `~/.local/state/lhde/luxshell-state.ini` keeps only luxshell's runtime state (the tile order; launch
counts are in `luxshell-mfu.ini`).

**Your themes.** `~/.config/lhde/themes/NAME.theme` are your theme files (docs/THEME-FORMAT.md): a `base` theme with some keys
of its own. They are listed with the shipped themes in the settings flyout (taskbar or sidebar menu Properties) and Display
Properties; `lhde-theme set NAME` or `xprop -root -f _LH_THEME 8u -set _LH_THEME NAME` selects one from a terminal. Save As (the
flyout's *Save as...*, Display Properties, `lhde-theme save-as`) writes the selected theme with its current layer as one.
Which value wins: the current layer (`settings.ini [current]`), then the theme file and its base chain, then the style's
defaults; `[desktop] wallpaper = none` (the flyout's "Show the wallpaper" off) always wins. A name that is not a theme is
ignored by everybody (the current theme stays; luxwm and luxshell log it).

**Display Properties (flxp-settings).** flxp's dialog (`flxp-settings [--tab themes|desktop|appearance|effects]`, or `flxp
--settings`; also flxp's start panel Control Panel > Display Properties...) is the full settings UI on the same file: Themes (the
shipped themes and yours, Save As..., Delete), Desktop (background: "(None)" first, then every picture by name, as XP lists them,
the ones you browsed to among them; position; icon set), Appearance (explorer frame, taskbar kind, start menu, composition,
animations), Effects (font smoothing, shadows under menus, hiding underlined letters until Alt). Apply
writes settings.ini, sets `_LH_THEME` for a theme change and sends one `_LH_SETTINGS_CHANGED`; luxshell applies the theme,
composition (starts/stops picom), taskbar kind, start menu and wallpaper live, luxwm the frames and animations.

**Per-theme taskbar, composition.** The taskbar kind, the compositor switch, the icon set and the animations are theme keys
(`Shell.taskbar`, `Glass.composition`, `Desktop.icons`, `Glass.animations`; docs/THEME-FORMAT.md): a theme file says them, its
base chain or the style's defaults fill them in. Display Properties' Appearance tab and luxshell's settings flyout (and
`_LHSHELL_COMMAND taskbar KIND`) change them for the current theme only, into its current layer (`settings.ini [current]`,
"NAME (Modified)"); a value equal to what the theme gives anyway is dropped; Save As keeps it in a theme file of your own. So
aero4074 can have the classic bar while jade4074 keeps the Avalon one. luxshell applies the record at startup, on every theme
change and on `_LH_SETTINGS_CHANGED` (log `luxshell: taskbar A -> B`).

**Start menu: flxp's start panel everywhere.** flxp-taskbar's XP start panel is the start menu in every taskbar mode. With the
Avalon taskbar or none, luxshell runs `flxp-startmenu` (the same program without the bar, tray or struts; log
`$XDG_RUNTIME_DIR/luxshell-startmenu<N>.log`): it owns `_LH_STARTMENU_S0` and luxshell forwards the Avalon Start button and
Super to it (the panel opens above the Start button; Super or a click outside closes it). luxshell adopts one that already runs on
the display (also a `flxp-taskbar --start-menu-only` run by hand), restarts it when it dies (at most 5 times a minute, then nothing
opens until the settings change), stops it when you switch to the classic bar (which is the provider then) and on exit, always by
its own pid checked against the display. flxp's panel has a Control Panel cascade whose *Display Properties...* starts
flxp-settings; luxshell's settings flyout is reachable from a terminal with `xprop -root -f _LHSHELL_COMMAND 8u -set
_LHSHELL_COMMAND settings`. The Avalon Start button shows its pressed image while flxp's panel is open: the provider sets the root
property `_LH_STARTMENU_OPEN` (1 open, 0 or deleted closed; docs/CLIENT-PROTOCOL.md); with a provider that does not set it
luxshell keeps the button pressed from the click (or Super) until the panel's window unmaps, or until the next click on the button.

`settings.ini` keys of the shell (luxshell's, and the start panel's `[start] pinned`; luxshell writes the defaults of the marked ones when missing):

| Section | Key | Values |
| --- | --- | --- |
| `[theme]` | `name` | the session theme: a theme file's name, an alias or a bare style (mirrors `_LH_THEME`) |
| `[desktop]` | `wallpaper` | absent (default: the theme's `Desktop.wallpaper`) or `none` (no picture in any theme, solid #3a6ea5; `LHSHELL_WALLPAPER=0` forces it) |
| `[desktop]` | `black` * | `0` (default): a maximised window darkens only its own frame (luxwm) and the bars' black layers; `1`: the whole desktop also turns black |
| `[desktop]` | `max_fade_ms` * | `0` (default): the bars' black layers switch at once when a window is maximised or restored; a number: a fade in ms (4074: 400) |
| `[taskbar]` | `start_menu` | the menu the classic bar's Start button opens: `panel` (XP's start panel, default) or `classic` (the classic popup menu); flxp-taskbar reads it at every open. Next to the Avalon bar the start menu is the panel. |
| `[taskbar]` | `quicklaunch` | the classic bar's Quick Launch toolbar: `1` (default) or `0`; its menu's Toolbars > Quick Launch writes it |
| `[taskbar]` | `locked` | the classic bar's Lock the Taskbar: `1` (default) or `0` (the grippers show) |
| `[taskbar]` | `hide_inactive` | the classic bar's notification area: `1` (default, XP's "Hide inactive icons": two or more icons unchanged for an hour go behind the chevron) or `0` |
| `[taskbar]` | `autohide` * | `0` (default) or `1` |
| `[taskbar]` | `rows` * | 1 (default), 2 or 3: the top-edge drag writes it |
| `[sidebar]` | `mode` * | `full` (default), `minimized`, `pinned`; Super+h minimizes and restores |
| `[sidebar]` | `animate` * | `0` (default: mode changes at once, as 4074's) or `1` (the sidebar slides, the taskbar's end follows it) |
| `[sidebar]` | `width` * | 100..600 px (default 150): the SidebarSizer drag writes it |
| `[sidebar]` | `stacking` * | `top` (default: the sidebar is above the windows with its strut, runs the full height, on top at the corner, the taskbar is shortened by its width; 4074) or `bottom` (part of the desktop: under the windows, `_NET_WM_STATE_BELOW`, no strut; the Avalon taskbar spans the full width over it and the sidebar, in every mode, ends at its top; follows taskbar autohide). Super+s toggles it live; settings flyout *Sidebar* |
| `[sidebar]` | `with_classic` * | `0` (default: no sidebar while the classic taskbar runs; its mode returns with the Avalon one) or `1` (the sidebar stays, above the classic bar) |
| `[sidebar]` | `yield_bottom` | `1` (default: the sidebar ends above another dock's bottom strut, e.g. the classic taskbar) or `0` |
| `[sidebar]` | `locked` | `1`: the width sizer does not drag (the sidebar menu's *Lock the Sidebar*) |
| `[clock]` | `pinned`, `pack` | `1` (pinned at the bottom) or `0` (a tile in the list), chosen in the pack `pack` (the clock's menu writes both); other packs use their own default: pinned in 4074-aero, 4074-slate and 5112-aero, a tile in 4051-slate |
| `[clock]` | `layout` * | `default`, `digtime`, `digtimemonthday`, `digtimeweekday`, `minical`, `cal` |
| `[start]` | `pinned` | flxp's start panel's pinned programs, `a.desktop;b.desktop` (desktop ids, `terminal`, `explorer` or a command line; default `terminal;explorer`) |
| `[quicklaunch]` | `dir` | the Quick Launch tile's folder (default `~/.config/lhde/quicklaunch/`) |
| `[commands]` | `logoff`, `standby`, `shutdown`, `restart`, `lock` | session commands ("The session" above) |
| `[commands]` | `taskbar` | the classic taskbar for `Shell.taskbar = classic` and, with `--start-menu-only`, the start-menu provider (default: `$LHSHELL_TASKBAR_CMD`, else `flxp-taskbar`) |
| `[commands]` | `picom` | the compositor command for the rule above (default: `$LHSHELL_PICOM_CMD`, else picom with `picom-glass.conf` and glx) |
| `[commands]` | `filemanager`, `run`, `search` | file manager for the places (default flxp, rox, else xdg-open); Run, Super+R (default: the start menu's Run dialog, as Start > Run...; luxshell's own run box when no start menu runs); Search (default: luxshell's box, which starts the best-matching program) |

`~/.local/state/lhde/luxshell-state.ini` (`LHSHELL_STATE` another file): `[sidebar] tiles` = the tile order,
`notifications;clock;power` (written by Move Up / Move Down; default: the pack's list). Beside it: `luxshell-mfu.ini` (the start
menu's launch counts), `luxshell-notifications` (the notification history), `luxshell-icons/<size>/` (icons converted to PNG;
delete freely).

## Shell extras: toasts, tray icons, power (luxshell)

**Toasts need a session bus.** luxshell serves `org.freedesktop.Notifications` on the bus named by `DBUS_SESSION_BUS_ADDRESS`
(a real `lhde-session` starts one of its own when the login has none). On a desktop whose bus already has a notification daemon
(dunst), luxshell does not take the name from it (it logs "owned by another notification daemon ... toasts off" and runs without
toasts). Give the lab its own bus and start luxshell and the clients with it:

    eval $(dbus-launch --sh-syntax)          # or: dbus-run-session -- sh, then start everything from that shell
    echo $DBUS_SESSION_BUS_ADDRESS > /tmp/lab-bus    # so other terminals can join: export DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/lab-bus)
    DISPLAY=:2 setsid build/bin/luxshell &
    DISPLAY=:2 notify-send "Hello" "from Longhorn"
    DISPLAY=:2 notify-send -A ok=OK -A no=Cancel "Question" "Pick one"   # prints the chosen action

(A bus started by hand is yours to stop: `kill $DBUS_SESSION_BUS_PID`.) Without `DBUS_SESSION_BUS_ADDRESS` luxshell does not
autolaunch a bus; toasts are simply off. Toasts appear above the taskbar, left of the sidebar (Longhorn's placement);
`toast_place = "sidebar"` in a pack's `shell.lua` (`share/packs/*/shell.lua`) puts them over the sidebar's top.

**Tray icons** go into the sidebar's "Notifications" tile (XEmbed system tray, `_NET_SYSTEM_TRAY_S0`). Start tray apps after
luxshell, on the same display (most also want the same session bus): any XEmbed tray app, e.g. `blueman-applet` (needs bluetoothd
and the system bus), `nm-applet`, `pasystray`, `volumeicon`, or the test icon `make build/luxshell/tests/trayicon &&
DISPLAY=:2 build/luxshell/tests/trayicon '#3399ff' &` (an ARGB circle; click cycles its colour; a second argument makes it exit
after that many seconds). Apps that only speak StatusNotifierItem (D-Bus, KDE/Ayatana style, no XEmbed fallback) do not show
up. Stop luxshell with a plain `kill` (SIGTERM): it hands the icons back unmapped, and the apps re-dock when luxshell returns.

**Notification History tile** (on by default in the 4074 packs, as in 4074): every notification luxshell receives (except those
with the `transient` hint) is kept, newest 100, in `~/.local/state/lhde/luxshell-notifications` and survives a restart. The tile
is 4074's time line: the newest eight as speech bubbles along the bar, the newest at the right edge, older ones further left,
close ones piled in stacks of up to four; yellow = not seen yet, grey = seen (its toast was clicked or closed by you, or the
history flyout was opened). Point at a bubble for its time and text, click it to see the toast again. A click elsewhere on the
tile opens the flyout: the full list by day, newest first (time, bubble, title in orange, text), a click on a row shows the toast
again, the wheel scrolls, and *Delete All Notifications* at the bottom (also in the tile's and the flyout's right-click menu)
empties the history. An app that withdraws its notification (`CloseNotification`) takes it out of the history too. Minimized,
the bar shows the bell with the number of unseen notifications in the taskbar; click it for the flyout.

**Quick Launch tile** (default in the 4074 and 4051 packs): the `.desktop` files of `~/.config/lhde/quicklaunch/` (or the
directory in `settings.ini [quicklaunch] dir`) as 16 px icons in rows of five, in file-name order; click to start, point for the
name. On the first start luxshell creates the folder with copies of your browser, mail client, flxp and a terminal; add, remove
or rename files there (the tile follows within seconds; *Open Quick Launch folder* in the tile menu opens it). Minimized, the
icons sit in the taskbar.

**Power tile** reads the batteries through liblhde's hardware layer (`lhde-hw battery`: `/sys/class/power_supply` on Linux,
`hw.acpi.battery` on FreeBSD) every 30 s and when the system reports a change; click it for the details flyout.
`LHDE_HW_FAKE=/some/dir` (with `sys/class/power_supply/BAT0/{type,status,capacity,...}` and `AC/{type,online}` files) fakes a
battery for screenshots.
`LHSHELL_DEBUG=1` makes luxshell log events and paint times (CLOCK_MONOTONIC ms) to stderr.
