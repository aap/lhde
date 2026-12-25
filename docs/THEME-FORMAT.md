# Theme files

The theme model of lhde: components chosen independently and referenced by name, tied together by Windows-style `.theme` files,
resolved by liblhde for every program. Sections 1 to 8 are the format as it is implemented (liblhde/theme.c, `lhde-theme`).
How the format was arrived at (the open points, aap's decisions, the work split between the sessions and their status reports
of 2026-10-28, formerly sections 9 to 15 of this file) is in docs/history/THEME-FORMAT-status.md.

Decisions in force (from that history):
- The `-xp` backports are gone: every component renders the theme's one style natively through wuxtheme.
- Luna may come from XP (`styles/luna`, from the Server 2003 ISO) or from a Longhorn build (`luna4051`, `luna4074`); the shipped
  `luna*` themes name `luna` and fall back to `luna4051`.
- XP-family resources (`resources/xp`, `resources/2k`) come from the Server 2003 and Windows 2000 ISOs; flxp reads XP and 2000
  art by resource id from them, never from a source tree.
- Themes and Appearance are apart, as in Windows: a theme file is never written by a settings change. Every change goes into the
  current layer (`settings.ini [current]`, shown as "NAME (Modified)", section 3); Save As writes a theme file; selecting
  another theme drops the layer.
- Frame set names are kept as the importer and the frame regression know them (`jade4074-classic`, `slate4074-classic`,
  `luna4051-*`, `realaero`, ...); `realaero` (Lucas Brooks' RealAero, docs/USAGE.md "The Aero patches for 4074") was called
  `aero-patch`, which stays an alias of the `aero4074` theme.

## 1. Two layers
**Components**, each chosen independently and referenced by **name**:

| kind | where (relative names, looked up in `~/.config/lhde`, the Windows tree's `index/`, `$PREFIX/share/lhde`, the build tree's `share/`: docs/LAYOUT.md "The three trees") | what it is |
| --- | --- | --- |
| style | `styles/NAME.msstyles` (or `styles/NAME/*.msstyles`), shellstyle.dll beside it | the visual style: controls, classic decorations, menus, start panel |
| scheme | `styles/NAME.scheme` | a classic Appearance scheme (Windows Standard, Brick, ...) for `style = classic` |
| frames | `frames/NAME/` (`theme.ini` shipped + pixels in `lhde-windows/generated/frames/NAME`) | luxwm's frame set: glass, or a non-composited reskin (vision buttons) |
| pack | `packs/NAME/` (`shell.lua` shipped; pixels in `lhde-windows/generated/packs/<build>`) | luxshell's Avalon bars, per build and family: `4051-slate`, `4074-slate`, `4074-aero`, `5112-aero` |
| navbar | `navbar/NAME.ini` | navigation-bar layout family: `4051`, `4074`, `vision` (later `5048`, `5112`) |
| icons | `icons/NAME.theme` | an icon set recipe (keys -> `resources/<build>/shell32.dll#id`, or `file:PACK/PATH` of an icon pack imported with `lhde-import --icons`: docs/USAGE.md "Icon packs") |
| wallpaper | `wallpapers/[GROUP/]NAME.ext` | one `/` allowed: the build group (`4074/Bliss`) |
| fonts | `fonts/NAME/`; `fonts/fontlink.ini` (shipped) | per build (`4074`, `5112`), then fontconfig; `fontlink.ini` is font linking's table, Windows' FontLink\SystemLink (`[SystemLink]` `Family = Linked, ...`): the faces that draw what a family lacks, before fontconfig's choice (docs/USAGE.md "Font linking") |
| resources | `resources/BUILD/` | the build's DLLs (shell32, imageres, explorer, browseui, Avalon) |

Names: `[a-z0-9._-]+` (wallpapers: plus one `/`). Importers name by build (`aero5048`, `aero5112`,
`realaero`, `jade4074`, `slate4051`); a hand-dropped file keeps its stem unless that collides.
A path (absolute or `~/`) is accepted in the user's own theme files only.

**Theme files** tie them together, like Windows `.theme` files: shipped in
`$PREFIX/share/lhde/themes/NAME.theme` (source: `share/themes/`), the user's in
`~/.config/lhde/themes/NAME.theme`. A bare style in `styles/` is also a theme (section 5) for the resolver and `lhde-theme`;
Display Properties lists theme files only and offers the styles on its Appearance tab ("Windows and buttons"), as Windows
keeps Themes and the visual style apart (2026-10-28). That list is the curated set: the styles some theme file (shipped or the
user's) resolves to, Windows Classic style, and the selected style when it is neither; an imported file no theme names is
reachable by naming it in a theme file (or as a bare style through `lhde-theme set`).

## 2. The file
```ini
[Theme]
name     = Jade (4074)          ; display title
base     = jade4074             ; optional: inherit every key not set here
build    = 4074                 ; optional: the build whose resources/fonts are the default (else from the style)

[VisualStyle]
style    = jade4074             ; styles/; "classic" = no visual style
color    = Default              ; scheme name inside the file; absent = the style's first
size     = Normal               ; absent = the style's first
scheme   = brick                ; only with style = classic: styles/brick.scheme
shellstyle = auto               ; auto = the one beside the style for this colour

[Glass]
frames         = jade4074       ; composited frame set; none = no glass (classic decorations)
frames_classic = none           ; non-composited frame set; none = the style's own decorations (default)
composition    = auto           ; auto (a compositor when the theme has glass frames) | 1 | 0
animations     = 4074plus       ; 4074plus | 4074 | 5048 | invented | none

[Shell]
taskbar  = avalon               ; avalon (luxshell) | classic (flxp-taskbar) | none
pack     = 4074-aero            ; packs/, for taskbar = avalon
sidebar  = full                 ; full | minimized | pinned | none
start_icon = windows            ; the picture in place of the Windows flag (section 2b): windows | windows:BUILD (2k, xp, 4074) | lhde
                                ; | linux | freebsd | auto | file:PACK/PATH | a path | an icon key

[Explorer]
chrome   = longhorn             ; auto | xp | longhorn: the Explorer's own look, under any window manager (CLIENT-PROTOCOL
                                ; "Without luxwm"); auto = longhorn while luxwm runs; flxp.ini's look overrides (docs/SETTINGS.md)
navbar   = 4074                 ; 4051 | 4074 | vision | none (later 5048, 5112): a layout family
navbar_preset = medium          ; family-specific size: 4074 small|medium|large|xlarge; vision small|big
taskpane = top                  ; top | bottom: where flxp's Longhorn task band goes, under the command bar (4051) or under the
                                ; list (mirrored; basic/aero 5048 and 5112: close to Vista's details pane, a choice, not the builds')
look     = auto                 ; auto | xp | xpx: auto = chrome's look; xpx = the XP-extended look (a vision look: XP's chrome
                                ; with the places pane, the details pane and the Longhorn views; docs/USAGE.md), for XP-era styles

[Desktop]
wallpaper = 4074/Bliss          ; wallpapers/; none = colour only
mode      = fill                ; fill | fit | center | tile | stretch
color     = 58 110 165          ; background colour
icons     = longhorn4074        ; icons/NAME.theme, or wine (the built-in set); lhde_icon_sets lists them

[Fonts]
fonts     = 4074                ; fonts/, then fontconfig
smoothing = standard            ; standard | cleartype | off

[Cursors]                       ; reserved
[Sounds]                        ; reserved
```
Not in a theme (per user, `settings.ini` / `flxp.ini`): the current theme name, sidebar stacking,
width, autohide, locked, rows, clock layout; the default folder view and per-folder views, Folder
Options, window sizes, terminal, file associations, bookmarks.

Who draws a navbar family is the resolver's business, not the theme's: today `4051`/`4074` are flxp's
own header and `vision` is luxnav; when luxnav reproduces 4051/4074 pixel for pixel (flxp's header is
the reference), the resolver switches and no theme file changes. `composition = 1` with `frames = none`:
the compositor runs (shadows, animations), windows keep classic frames; nobody should expect glass.

## 2a. The classic look: `[Colors]`, `[Metrics]`, schemes (2026-10-28)
With `style = classic` (no visual style) the look is Windows' classic one: system colours and non-client metrics. A theme
file (or the current layer, section 3) may set them directly; `scheme = NAME` names a classic Appearance scheme,
`styles/NAME.scheme`, which gives every key the files leave out. Without a scheme the built-in classic colours apply (wux's
table = XP's "Windows Standard"), so "Windows Classic style" works without any import.
```ini
[Colors]                        ; the COLOR_ constant's name without COLOR_ (case-insensitive), "R G B"
activecaption = 10 36 106       ; scrollbar background activecaption inactivecaption menu window windowframe menutext windowtext
                                ; captiontext activeborder inactiveborder appworkspace highlight highlighttext btnface btnshadow
                                ; graytext btntext inactivecaptiontext btnhighlight 3ddkshadow 3dlight infotext infobk
                                ; alternatebtnface hotlight gradientactivecaption gradientinactivecaption menuhilight menubar
[Metrics]                       ; NONCLIENTMETRICS in pixels, fonts as "Face, size[, bold][, italic]" (size: points; negative:
                                ; pixels, LOGFONT's lfHeight, as the importer writes them)
borderwidth = 1                 ; scrollwidth scrollheight captionwidth captionheight smcaptionwidth smcaptionheight
captionfont = Tahoma, 8, bold   ; menuwidth menuheight; captionfont smcaptionfont menufont statusfont messagefont icontitlefont
```
A scheme file `styles/NAME.scheme` has the same `[Colors]` and `[Metrics]`, a `[Scheme] name = Title` (and `sizes = Normal, Large
Fonts, Extra Large Fonts`), and per font size `[Metrics:SIZE]` (and `[Colors:SIZE]` when the colours differ): `VisualStyle.size`
picks one (XP's "Font size": Normal, Large Fonts, Extra Large Fonts). Schemes are the user's own data: `tools/lhde-schemes`
imports XP's and Windows 2000's from the install media's default hive (`HIVEDEF.INF`, `Control Panel\Appearance\Schemes`),
run by lhde-import for the `xp` and `2k` sources. Resolution: theme files, then the current layer, then the scheme's keys for
what is still absent (source `scheme`); a scheme named but not imported falls back to `none` (the built-in colours).
Only the classic look reads them: a visual style brings its own `[SysMetrics]`. With the classic look `Colors.background` is
the desktop colour (COLOR_BACKGROUND) under the wallpaper; `Desktop.color` when the scheme and the layer have none.

## 2b. The Start button's picture: `Shell.start_icon`
What flxp draws where Windows draws its flag: flxp-taskbar's Start button (explorer.exe's startclassic.bmp 176, 16x16, without
a visual style; start.bmp 143, 25x20, its flag in the left 20 columns, with one) and the Explorer's brand band at the right of
its toolbar row (shell32's IDB_BRAND_BITMAP_MICRO 240, frame 0: the flag in the 20x19 box at (1, 1) of the 22 px frame).
The picture takes the flag's place at the flag's height (16 px classic, 20 px under a style, 20 px in the brand) at its
left edge; the button's size and the text do not move. luxshell's Avalon Start buttons are their pack's bitmaps and do not
change.

| value | the picture |
| --- | --- |
| `windows` (default) | the imported flag, as without the key (XP's, else Windows 2000's; neither: flxp-taskbar's own waving flag, section 6) |
| `windows:BUILD` | that build's own flag, whatever the theme: `resources/BUILD/explorer.exe`'s IDB_START 143 on a styled button, IDB_STARTCLASSIC 176 on the classic one (without 176: 143 at 16 px), and frame 0 of its micro brand in the brand band (see below); a Longhorn build's from `resources/BUILD/shellbrd.dll` (see below). A build not imported, or without a flag of its own, is `windows` |
| `lhde` | lhde's own mark: two overlapping application windows, `share/icons/flags/lhde-SIZE.png` |
| `linux` | a penguin, `share/icons/flags/linux-SIZE.png` |
| `freebsd` | a red daemon's face with horns, `share/icons/flags/freebsd-SIZE.png` |
| `auto` | `linux` or `freebsd` by uname's system name, `lhde` on any other system |
| `file:PACK/PATH` | `icons/PACK/PATH` of the data directories, as the icon set recipes take it (an imported icon pack, or the user's own under `~/.config/lhde/icons/`) |
| a path (`/...`, `~/...`) | the user's own picture: PNG, ICO (its largest image), BMP, JPEG, WebP |
| anything else | an icon key of the icon sets (section 9: `computer`, `notepad`, ...) |

The three drawings are lhde's own, made in code by `tools/start_icons.py` at 16, 20, 24 and 32 px (docs/LAYOUT.md "Asset
policy"); a size without a drawing, and every other source, is resampled from the source's 32 px (or largest) image with the
thumbnail resampler (`gdi::resample`) and centred in the square. What cannot be loaded draws the flag. settings.ini
`[taskbar] start_icon` (docs/SETTINGS.md) overrides the theme's value for every theme; Display Properties' Shell tab sets it.

The builds' flags (`windows:BUILD`, BUILD a source id of `share/sources`): Windows 2000's and XP's explorer.exe have a
Start bitmap. `windows:2k` is 2000's one IDB_START, 16x16 at 4 bits on the button face's 192 192 192 (keyed: that grey and
magenta are transparent), on the classic button as it is and centred in the left 20x20 of the styled button's 25x20 cell;
its brand is browseui's 306 (22 px frames). `windows:xp` is XP's 32-bit start.bmp (25x20) and startclassic.bmp (16x16) with
their alpha, and shell32's IDB_BRAND_BITMAP_MICRO 240. The Longhorn builds' explorer.exe (4042, 4051, 4074, 5048, 5112) has
neither 143 nor 176, and their shell32 no 240: their Start bitmaps are in the shell branding DLL,
`Windows/Branding/shellbrd/shellbrd.dll`, imported as `resources/BUILD/shellbrd.dll` for 4051 and 4074. Its RT_BITMAP 1040
(25x20) and 1041 (16x16), both 32-bit with straight (not premultiplied) alpha, are the white four-pane flag with a dark blue
edge at its bottom and right that 4074's classic taskbar shows on its Start button; they take 143's and 176's places: 1040
as it is on a styled button, 1041 on the classic one, and the brand band shows the flag alone at 20 px (no micro brand).
The two bitmaps are the same in every Longhorn build's shellbrd.dll from 4042 to 5112 (4042, 4051, 4053, 4074, 5048, 5112);
only 4051's and 4074's recipes import it, so the other builds are not offered and are `windows`; `lhde-theme explain` says why.
A 4074 tree without shellbrd.dll (imported before it was in the recipe) has the flag's design from Jade:
`CompositedWindow.DEFAULTICON` (a 20x17 PNG stream with alpha, the glass frame's default window icon; Jade is 4074's default
look), its panes shaded where shellbrd's are white, from `styles/jade4074.msstyles`: centred in the left 20x20 of the styled
cell and shrunk to 16x14 in the classic 16x16 cell, alpha kept; with neither imported `windows:4074` is `windows`. No
Longhorn style carries a flag on its Start button: the 4042-4074 styles' `Start::Button` images (99x87 Plex and Jade, 99x99
Slate and Luna; three states) are flagless pills, their `Sidebar.STARTBUTTON` (28x22, Jade's 29x22 silver-white; Slate
4074's a 63x23 dark pill with the colour flag) is the sidebar's own button, and the Avalon Start button is imageres'
StartButton images (1156, 74x23 in 4051 and 4074; 1179, 78x28 in 4074) with the four-colour flag drawn into the dark pill.
ReactOS's 143 is ReactOS's logo and is never taken.

## 3. Values and inheritance
- **absent** = inherit from `base`, else the style-derived default (section 5); **`none`** = switched off.
- `base` chains, at most 8 deep, a cycle is an error.
- **The current layer** (2026-10-28; Windows' "NAME (Modified)"): editing in Display Properties never writes a theme file.
  `settings.ini [current]` holds the changed theme keys as `Section.key = value` plus `theme = NAME`, the theme they belong to;
  liblhde's resolver applies them on top of that theme's files (source `current`; the derived key `current` counts them), so
  `lhde_theme_resolve(NAME)` of the session theme, the published `_LH_THEME_RESOLVED`, luxwm, luxshell and flxp all see the
  same look. A key whose value the theme gives anyway is not kept. Selecting another theme clears the layer
  (`lhde_theme_select`, `lhde-theme set`); "Save As" writes `~/.config/lhde/themes/FILE.theme` (`base = NAME` and the layer's
  keys, or a copy of the user's own theme file plus the keys; `name =` the title given), selects it and clears the layer;
  Delete removes a user theme file (the selected one falls back to its base). API: `lhde_current_set_key`, `lhde_current_set`,
  `lhde_current_keys`, `lhde_current_clear`, `lhde_current_theme`, `lhde_theme_select`, `lhde_theme_save_as`,
  `lhde_theme_delete`, `lhde_theme_resolve_flags(NAME, LHDE_RESOLVE_FILES)` (the files only), `lhde_theme_resolve_with`
  (a preview of a layer not stored), `lhde_theme_resolve_current`.
- The one per-user key the resolver applies, below the current layer: `settings.ini [desktop] wallpaper = none` (luxshell's
  "Show the wallpaper" off) switches the picture off in every theme (source `settings`). No other settings.ini key is a theme
  key.
- `lhde_theme_set_key` (`lhde-theme set-key`, lhde-session's `taskbar` without a luxshell): the first change writes
  `NAME-modified.theme` with `base = NAME`, only the changed keys, `name = TITLE (modified)`, and selects it; Display Properties
  and luxshell's flyout write the current layer instead.

## 4. The resolver (liblhde, `<lhde/theme.h>`)
`lhde_theme_resolve(name)` returns one flat record `section.key = value` with inheritance, defaults and
fallbacks applied, and for every key where it came from (file, base, current, settings, scheme, default, fallback + reason).
luxwm and flxp link it, luxshell through a Lua binding. The root property `_LH_THEME_RESOLVED` carries
that record as `section.key=value` lines plus `theme=NAME` and `serial=` (the `_LH_SETTINGS_SERIAL`
it was resolved at); a client resolves itself when the property is missing or stale.

Derived keys besides the theme keys: `theme`, `file`, `chain`, `current` (section 3), `style.kind`, `style.format`,
`style.family`, `style.missing` and `path.*` (`<lhde/theme.h>`). `style.missing = 1` when the visual style the theme names is
not imported, or is broken (the style probe finds the image its push button names missing from the file: XP refuses such a
style), and the theme fell back to classic (section 6; a substitute style such as luna -> luna4051 is a style: `0`).
A theme with its style missing is not offered: Display Properties' Themes list, luxshell's settings flyout and flxp's start menu
Theme list leave it out (the selected theme stays listed), and `lhde-theme list` marks it "style missing". `classic` is always
complete. The lists ask `lhde_theme_has_style(NAME)` (the files only, without the current layer); a record has
`lhde_theme_style_missing(t)`.

## 5. Defaults from the style (a bare style, or absent keys)
| the style (wuxtheme: `ut_format`, classes, version info) | chrome | navbar | taskbar | pack | frames | icons |
| --- | --- | --- | --- | --- | --- | --- |
| v3 (XP format) | xp | none | classic | - | none | xp |
| v4 with CompositedWindow, 4051 | longhorn | 4051 | avalon if `<build>-<family>` exists, else classic | `4051-slate` | none | longhorn4074 |
| v4 with CompositedWindow, 4074 | longhorn | 4074 | as above | `4074-slate` or `4074-aero` by family (slate -> slate, jade/aero -> aero) | the frame set named like the style (an Aero patch dropped in under its own name: the one lhde-import makes, docs/USAGE.md "The Aero patches for 4074"), else none | longhorn4074 |
| v4 with DWMWindow/uDWM (5048, 5112) | longhorn | vision (aap: Vista falls back to luxnav with the patched aero resources) | classic | - | the frame set named like the style | longhorn4074 |
| classic | xp | none | classic | - | none | xp |
`composition` defaults to `auto`, `animations` to the build's own, `start_icon` to `windows`, fonts and resources
to the build. The build is the style's build-qualified name's (`jade4074`); a v4 style named without one that has
CompositedWindow (`twiwmtb-aero`) is 4074's, the one build whose styles have that class.

## 6. Fallbacks (never fail, look plainer, report it)
frames missing or no compositor -> `frames_classic`, else the style's decorations; pack missing ->
taskbar classic; navbar `vision` without luxnav -> `4074`; a navbar family whose art the style lacks ->
drawn buttons; a classic (msstyles) frame set whose style is not imported and that has no pixels -> none (the
style's own decorations, classic for classic). The free chain, ReactOS last (it keeps Windows' resource ids;
docs/USAGE.md "Getting the Windows resources"): a visual style missing -> classic (`style.missing = 1`: section 4, the
theme is not listed); icons missing -> the first of `xp`, `2k`, `reactos` whose
recipe and `resources/<source>` are imported, else the built-in Wine set (`wine` chosen is that set, never a fallback); the build's resources missing ->
`resources/xp`, `2k`, `reactos`, else drawn art; the build's fonts missing -> `fonts/reactos`, else
fontconfig's. luxwm registers the first imported `marlett.ttf` of a Windows build, ReactOS's when there is
none; flxp registers every imported build's fonts with `fonts/reactos` in a tier asked after them, so a family both have
(Tahoma, Marlett, Microsoft Sans Serif) comes from the Windows build. Each substitution is in the resolved record's "came from" (`path.resources` and `path.fonts` keep the
setting and say "fallback: ..." in their why); `lhde-theme explain` shows `missing -> fallback SOURCE`.

With only the free pack imported (the free baseline, a test configuration: `make check-free`; the sources reactos and
free): `classic` and the four ReactOS themes (`lunar`, `modern`, `mizu`, `lautus`) resolve fully, their wallpapers the free
source's Pexels photos (`free/timmossholder-9398211`, `free/diva-30887567`, `free/marek-piwnicki-12966762`,
`free/ian-panelo-8669635`, and aerovision's `free/karoldach-582486`: aap's choice, taste; the pack carries six more photos for Display Properties' list); every other theme resolves to Windows Classic with
ReactOS's icons, fonts and resources. Microsoft-only by nature, with no free stand-in: the Luna, Longhorn and
Vista visual styles and everything made from them (the frame sets, the glass, luxshell's packs and imageres
art, the 4051/4074 navigation headers' art), XP's shellstyle.dll (the task pane's Luna bitmaps), the start
panel's Log Off buttons (explorer.exe 7010/7011) and chess tile (logonui.exe 114), comctl32 6.0's file dialog
strips, the classic Appearance schemes (ReactOS's hive has them only in Vista's form: the built-in Windows
Standard stands in), and the builds' wallpapers. The start button's flag (explorer.exe's start.bmp 143 and startclassic.bmp
176) is XP's or Windows 2000's; ReactOS's 143 is ReactOS's logo and is not taken: without XP's or 2000's explorer.exe
flxp-taskbar draws a waving four-pane flag of its own (taste), or the picture `Shell.start_icon` names (section 2b: lhde's
own drawings are repository files, not imported art, so they are there in the free baseline too). ReactOS's own styles draw no flag at all (their Start::Button
image carries their logo and hides the content; such a TRUESIZE button, Watercolor Lite's too, is at least its image's
width, as their content margins give it on XP).

## 7. Runtime
`_LH_THEME` = the theme name. Whoever changes it writes `settings.ini [theme] name` first, then the
property, then `_LH_SETTINGS_CHANGED`. Picking a picture is an Apply into the
current layer (section 3), and flxp-desktop reads the resolved record like everyone else. A change of the current layer is a
settings.ini write: `_LH_SETTINGS_CHANGED`, and every client resolves the session theme again (its record now has the layer).

## 8. The shipped themes (aap's themes.txt)
| theme | style | glass / classic frames | composition | pack | navbar | wallpaper |
| --- | --- | --- | --- | --- | --- | --- |
| `slate4051` | slate4051 | - / slate4051 | off | 4051-slate | 4051 | 4051 field |
| `slate4074` | slate4074 | - / slate4074 | off | 4074-slate | 4074 (4 sizes) | 4074/Bliss (leaves) |
| `jade4074` | jade4074 | - / jade4074 | off | 4074-aero | 4074 | 4074/Bliss |
| `aero4074` | realaero (RealAero by Lucas Brooks, imported by the user) | realaero / jade4074 | auto | 4074-aero | 4074 | Aero Enmeshed |
| `aerovision` | realaero (RealAero) | aerovision / jade4074 | auto | 4074-aerovision (jade for now) | vision (small, big) | chadDesktop demo |
| `slatevision` (TODO) | slate4074 | - / slatevision (Aero caption buttons) | off | 4074-slate | vision | cherry blossom |
| `metalvision` (?) | jade4074 | - / metalvision | off | 4074-aero | vision | ? |
| `basic5048` / `aero5048` | aero5048 | aero5048 / jade4074 | off / on (`aero5048: base = basic5048`) | - (classic bar) | vision | 5048's own |
| `basic5112` / `aero5112` | aero5112 | aero5112 / jade4074 | off / on | - | vision | 5112's own |
| `plex4042` | plex4042 (4042 main) | - / the style's own | off | 4042-plex | none (XP chrome) | 4042main/Bliss (the M6 picture) |
| `luna`, `luna-olive`, `luna-silver` | luna-xp | - / luna4051-* | off | - | none (XP chrome) | Bliss (XP) |
| `lunar`, `modern` (Light), `mizu`, `lautus` | ReactOS's own (build reactos, free) | - / - (the style's own) | off | - | none (XP chrome) | Pexels photos of the free source (taste: aap's) |
| any dropped XP style | itself | - | off | - | none | - |
Later: plex of other builds (4015, 4029, 4039), plex vision.


## 9. Window and program icons (`icons/apps.ini`, liblhde `<lhde/icon.h>`)
Every place that shows a window's or a program's icon asks liblhde one question, `lhde_app_icon(class, instance,
desktop_id, size, ...)`: luxwm's caption and Alt+Tab switcher (docs/LUXWM.md "Task switcher"), luxshell's task buttons
(docs/SHELL-DESIGN.md 3.1), flxp-taskbar's buttons, the Explorer's Open With list and the Properties sheet's "Opens with"
row. First answer wins:

| step | what |
| --- | --- |
| own | the window's `_NET_WM_ICON` (the caller reads it and passes it in) |
| class | the class map below: the window's `WM_CLASS` class or instance -> an icon key |
| desktop | the program's `.desktop` file: the id given, else the one whose `StartupWMClass` is the class or instance, else the one named like them (`xterm.desktop`, a reverse-DNS id ending in `.Class`); its `Icon=` through the XDG icon theme (the GTK icon theme, its `Inherits`, `hicolor`, then `/usr/share/pixmaps`; PNG files only) or as an absolute path |
| (hint) | the window's `WM_HINTS` icon pixmap (xterm's): the consumers that read X try it here, before the generic icon |
| generic | the icon set's `exe` key, the generic application icon (shell32.dll #3, XP's IDI_APPLICATION art) |

A key is looked up in the session's icon set (`Desktop.icons` resolved: `path.icons`), then in its recipe's `[theme] fallback`
recipes, then in the free chain `xp`, `2k`, `reactos`, then in Wine's set (flxp's `res/icons/wine.theme`): the first whose
source file is imported. `lhde-theme icon CLASS [INSTANCE]` prints what a window of that class gets and from where;
`lhde-theme icon --key KEY [--set ICONS]` one key's image.

**The class map** is `[classes]` of `icons/apps.ini`, read from every data directory, the user's `~/.config/lhde/icons/apps.ini`
first, then the shipped `share/icons/apps.ini`; within a file the first matching line wins:
```
[classes]
urxvt rxvt* xterm st alacritty kitty foot *terminal* cmd = cmd   ; patterns: shell globs, without case, several to a line
flxp-settings = display
luxpad = notepad
firefox* = browser
```
The right side is an icon key of the recipes; a value no recipe knows is taken as an XDG icon name or an absolute path.

**The keys** of the window and program icons, in every recipe (`share/icons/*.theme` `[icons]`); the source files are
imported by the source recipes (`share/sources/xp.ini`, `2k.ini`, `4074.ini`, `reactos.ini` take `cmd.exe`, `desk.cpl`,
`notepad.exe`):

| key | XP (and 4074: the same ids) | Windows 2000 | ReactOS |
| --- | --- | --- | --- |
| `exe` | shell32.dll #3 | shell32.dll #3 | shell32.dll #3 |
| `cmd` (console windows) | cmd.exe `IDI_APPICON` | cmd.exe `IDI_APPICON` | cmd.exe #1 |
| `display` (Display Properties) | desk.cpl #100 | desk.cpl #100 | desk.cpl #100 |
| `notepad` | notepad.exe #2 | notepad.exe #1 | notepad.exe #521 |
| `explorer` | explorer.exe #100 | explorer.exe #100 | explorer.exe #100 |
| `browser` | explorer.exe #253 (the start panel's Internet) | shell32.dll #14 | explorer.exe #253 |
| `mail` | explorer.exe #254 (the start panel's E-mail) | none: the free chain answers | explorer.exe #254 |

A resource id in a recipe is a number or, as cmd.exe's, a name (`pe:cmd.exe#IDI_APPICON`). ReactOS answers every key of
every recipe (make check-free checks it).
