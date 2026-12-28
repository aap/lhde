# Bugs and measurable gaps

One line per concrete item (two at most), dated when it was recorded, grouped by area. A fixed item leaves in the commit that
fixes it; an item found wrong or decided against leaves with a one-line reason in the commit message. Longer things are a plan
file (plan/*.md); wishes are plan/IDEAS.md. "(check)" marks an item that may already be done.

## Explorer (flxp)
- 2026-12-25 The 4051 command bar's "Views" tooltip stays up over the Views drop-down's menu once it opens (lab, slate4051).
- 2026-12-25 The Views drop-down offers Details, Tiles, Icons; the five stops of 4074's slider (Large, Medium, Small Icons) are only
  Ctrl+3..5 and the Zoom slider now that view_menu = toolbar hides the pane's view button (a stops section in it, if wanted).
- 2026-12-25 LISTVIEW_TrackMouse (wine's list view: after a press, until a move or the release) peeks without waiting: it spins a core
  while a box or menu runs inside it (seen with the band's editor before its save was deferred).
- 2026-12-25 The Longhorn views (and the XP-extended look's) lose the selection on a Shift or Super press under Xvfb without a window
  manager (slate4051, `xdotool key shift` after --select: the band says "5 items"); XP's Details keeps it. Maybe the listview's keys.
- 2026-12-25 A view change that refills the list (thumbview::enter_at, e.g. Icons 48 -> 96) drops the selection in the Longhorn views.
- 2026-11-16 flxp never sets NO_HEADER_PIXMAP (dwmapi's DWMWA_FLXP_FRAME_FLAGS masks bit 4 off), so under jade4074/slate4074 luxwm
  renders a _LHWM_HEADER_PIXMAP for the navbar header, which draws itself, on every focus change and resize (CLIENT-PROTOCOL.md says it does).
- 2026-11-16 aap: in Details only the area around an unselected row's text counts as the file (hover, click), a selected one's whole row
  does. Not reproduced headless (aerovision, jade4074, slate4051 Details: hover and click take every column; detailsrow.sh); case needed.
- 2026-11-16 slate4051's menu band hot frame (ExplorerMenu::Toolbar.BUTTON, bitmap 340) composites darker in flxp (lhbar.cpp: 45 56 7f
  over 24 43 8e) than ut-dump's render of it straight-alpha over the same colour (7e 8f b9, what lhde-firefox shows); one treats the alpha wrong.
- 2026-10-31 XP's Customize Toolbar dialog (View > Toolbars > Customize...: buttons, text options) is not there; only Icon Options is.
- 2026-11-13 After luna -> jade4074 -> classic the menu band's items sit 1 px off a fresh classic start's (File..Help, x 8..241;
  themeswitch.sh allows 0.5 %); a fresh classic Explorer draws a black 1 px line left of the Go strip that a switched one does not.
- 2026-11-13 The classic icon set (2k) has no Go glyph, so a classic Explorer has no Go button; XP's has one (WinXP-193211.png).
- 2026-10-31 The Filter box's text sits 2 px higher and 1 px further left than 4074's (Jade, 4074-dwm.png: cap top 8 px below the
  box's top, 5 px in; ours 6 and 4): 4074's box is not a plain Edit with a client edge (1 px rounded border).
- 2026-11-15 Shell.start_icon: the Explorer's brand band changes only at its next theme change, not live as the taskbar does.
- 2026-12-13 My Recent Documents (filedlg's RecentFolder, the Explorer's and the dialog's places bar) stats every recent file on the
  window's thread when opened: one on a mount whose server does not answer holds the window (startup does not touch it).
- 2026-12-13 The places bar takes no drops (the Longhorn pane makes a dropped folder a bookmark) and has no Rename; XP's bar had neither.
- 2026-12-13 New files in bold compare Date Modified only: a file copied in with its date kept (cp -p, an unpacked archive) is not bold.
- 2026-11-01 5048 and 5112: Display Properties still offers Small/Big/Concept header sizes for them; the Vista era has none.
- 2026-11-09 While a filter is on, 4051's band still says "N items in this folder" for the items shown (the status bar: "N of M").
- 2026-11-09 The panes do not follow an attribute changed by another program: changed_on_disk() refreshes the rows, not the Details
  rollout / 4051 band of the selection (setfattr in a terminal: old value until the selection changes).
- 2026-11-01 The 4051 band's invitation colour and the Choose Details dialog's layout are unmeasured choices.
- 2026-11-01 The property registry's defaults are not in a shipped data file with user overrides (the shape is there, no loading).
- 2026-11-15 Network folder: Tiles and the details leave out a picture's Dimensions, the infotip shows only the stored properties a
  column read; the lister could read the header (and the xattrs) for the items on screen.
- 2026-11-16 Network folder: one that turns out not to be one (gone, typed wrong, not readable) beeps and goes back where the
  window came from; XP says "... is not accessible" in a message box. A deleted one's watch still stats its parents on the UI thread.
- 2026-11-16 Network folder: a lister thread stuck in a hung server's stat holds the 15 other entries of its chunk until it returns.
- 2026-11-15 Network folder: what the user asks for still reads synchronously (Add Tag's selection_tags reads every selected
  file's xattrs, Open's mime_type stats and sniffs, Properties); 500 selected files = 500 round trips before the dialog.
- 2026-11-15 Network folder: the task band shows "Add a description" for the moment (0.1-0.3 s) before the lister has read the
  selection's stored properties; an edit begun then starts empty.
- 2026-11-15 The network thumbnail budget is per Loader: thumbview's and the two panes' loaders (preview.cpp) each have one, so a
  folder may read up to three budgets whole.
- 2026-11-14 Properties sheet, General page: the "Opens with" program's icon is drawn over the start of its name ("[icon]pad" for
  luxpad; lab, luna and jade4074, luxattr --general).
- 2026-11-13 Properties sheet: a binary value shows escaped (\xNN) in the Advanced list, but an edit of it is written back as text.
- 2026-11-13 Properties sheet: the Advanced list's in-place editor is one line, so a value of several lines (notes) cannot be edited.
- 2026-11-13 Properties sheet: several files with different comments show an empty Comment without the "(several values)" cue.
- 2026-11-13 Thumbnails the memory bounds refuse: a progressive JPEG above about 53 MP, an interlaced PNG, BMP or ICO above 25 MP;
  the JPEG's EXIF thumbnail (160 px) or a row-by-row read of the PNG's interlace passes would give them one.
- 2026-11-14 A thumbnailer child's memory is not bounded (posix_spawn has no rlimit action: a prlimit wrapper or fork+setrlimit).
- 2026-11-14 Thumbnailer entries take the type from the name only (a PDF without .pdf gets no thumbnail).
- 2026-11-14 lhde-postscript renders onto Ghostscript's default page when the file names no size (ImageMagick PS without
  setpagedevice is cropped to letter).
- 2026-11-14 A thumbnailer timeout leaves the failure marker until the file changes, also when the machine was only busy.
- 2026-11-13 The thumbnail disk cache (~/.cache/thumbnails) is never cleaned: drop large/ and normal/ entries of gone or
  months-unopened files.
- 2026-11-14 Folder Options' File Types: New Action's Browse... and Create New Extension's "Advanced >>" (collapsed) are missing.
- 2026-11-14 File Types: the rows show our icon set's file icons, not the icon theme's per-type icons; the measurements are
  ReactOS's template fitted to our 227 x 215 pages, not XP's.
- 2026-11-14 File Types: a Restore leaves empty [Default Applications] / [Added Associations] headers in mimeapps.list (GLib too).
- 2026-11-14 Default Programs: ten radio slots, so a role with more than nine programs shows the first nine (prefer= order).
- 2026-11-14 Default Programs: the terminal ([commands] terminal) is no role yet (candidates from Categories=TerminalEmulator).
- 2026-11-14 Default Programs: XP's "Enable access to this program" boxes and its Computer Manufacturer / Microsoft / Non-Microsoft
  configurations are not there; the layout is ours (XP's lives in Add or Remove Programs as one list of groups).
- 2026-11-14 With PREFIX=~/.local the role file and make install's lhde-mimeapps.list are one path (check that neither clobbers).
- 2026-11-01 Naming leftovers: 105 flxp functions and globals with external linkage nothing else references (nm: header::size,
  browser::zoom_at, shell::thumbs::md5_hex, ...): make them file-local or remove them, component by component.

## Desktop and bars (flxp-taskbar, the start panel)
- 2026-11-13 flxp-taskbar: the grippers of an unlocked bar do not drag (Quick Launch and the task band cannot move or resize).
- 2026-11-13 The tray chevron counts only an icon's changes as use (a click goes to the program); XP also counted clicks.
- 2026-11-13 The tray offers the default 24-bit visual, so an ARGB icon with a transparent surround shows it black
  (luxshell/tests/trayicon; luxshell's tray is 32-bit).
- 2026-10-31 Start panel, styled: XP's pinned items have a second line (the program's description) that ours lack.
- 2026-11-15 The Avalon packs' Start buttons keep their flag (bitmaps); a pack key for a separate flag image (as 4042's
  start_compose) would let them follow Shell.start_icon.

## Dialogs and wux
- 2026-12-13 wux sets no _NET_WM_PID or WM_CLIENT_MACHINE on its windows (xdotool search --pid finds nothing), and IsIconic is
  always FALSE: a program cannot tell it is minimized (plan/AURORA.md step 1).
- 2026-11-16 An Alt accelerator (TranslateAcceleratorW) loses the next key: DefWindowProc never sees the other key go down, so the
  Alt release enters the menu bar (wux/w32/defwnd.cpp g_menu_sys_key); luxfind passes the WM_SYSKEYDOWN on as a workaround.
- 2026-11-01 Appearance's style list shows a DisplayName outside Latin-1 as '?' (zxbiyao's 诛仙主题之碧瑶版(绿色) as
  ????????(??)): style_label goes through narrow strings.
- 2026-10-31 Keyboard cues: Wine's buttons, statics and tabs draw mnemonics without asking WM_QUERYUISTATE, so dialog labels stay
  underlined; XP hides them until Alt.
- 2026-10-31 Resize flicker (a lead): wux windows use ForgetGravity, so a glass window's transparent background shows before the
  repaint; try NorthWest gravity and a background of None under picom.
- 2026-11-01 4074's About box is Segoe UI 8 under Jade (4074-dwm.png); ours should name Segoe UI in its template under the
  Longhorn styles (MS Shell Dlg stays Tahoma).
- 2026-11-13 A dropped menu under Jade has a 1 px white line inside its outline where 4074's is the body's 245 grey
  (lh4074-083401.png: the Edit menu's outline at x=78, 245 from x=79).
- 2026-11-14 Ctrl+digit posts WM_CHAR of the digit (Ctrl+1 gives 0x31); Windows gives none for Ctrl+1..9.
- 2026-11-16 An Alt+key accelerator (TranslateAcceleratorW eats the WM_SYSKEYDOWN) leaves defwnd.cpp's Alt-alone flag set, so releasing
  Alt enters the menu bar's keyboard mode; Windows does not. mupf passes its Alt+Left/Right on to DefWindowProc instead.
- 2026-11-16 (check) ImageList_AddMasked of a 32 bpp CreateCompatibleBitmap strip drawn with GDI on magenta: some cells came out with a
  black background instead of transparent (mupf's first toolbar glyphs: the magnifiers, the page glyphs; the folder and arrows were right).
- 2026-11-16 wux does not coalesce WM_MOUSEMOVE (Windows keeps one move pending, the latest): a drag that scrolls on every move
  (mupf's hand) handles each X motion event, and a burst of them holds its paint back until it is through.
- 2026-11-16 GetCursorPos is still an XQueryPointer round trip: TrackMouseEvent's hover timer and some controls call it on mouse
  moves, and under a busy compositor each waits for its frame (the message loop itself no longer asks: message_pointer_pos).
- 2026-11-01 flxp-filedialog: a right click right after the pointer arrives opens the context menu and closes it at once (Xvfb,
  xdotool's burst press+release past a synchronous grab, as menus.sh works around) (check with a real mouse).

- 2026-12-25 wux: a Wizard97 exterior page (PSP_HIDEHEADER) shown after an interior page keeps stale pixels: Wine's subclass skips
  WM_ERASEBKGND and the sheet's watermark paint does not show through the child (luximport paints its own; other wizards will not).
- 2026-12-25 wux: TVS_CHECKBOXES under luna draws the checked state image as unchecked (the themed BP_CHECKBOX CBS_CHECKEDNORMAL
  drawn into Wine's state image list), and OpenThemeData(hwnd, "Button") on a tree view turns its expand buttons into radio buttons.

## luxshell
- 2026-12-13 The power tile's charging pulse (8 Hz while charging on AC) and the clock's second hand make the compositor repaint
  the whole screen 9 times a second (use-damage = false): idle picom 31.7 % (aero4074, lab glx) / Xvfb 41 % (xrender), 1 % without luxshell.
- 2026-12-13 luxshell's RSS grows 29 -> 37 MB over 1600 focus changes, levelling off (plan/AURORA.md); check it does stop.
- 2026-11-13 The taskbar view's tiles (taskbar_tiles) cannot be removed by the user.
- 2026-11-14 Font linking's table (share/fonts/fontlink.ini) is not loaded by luxshell, luxnav or luxwm's ut_ text: call
  ut_load_font_links(lhde_data_find("fonts/fontlink.ini")) at startup beside ut_add_font_dir.

## luxwm
- 2026-11-01 luxwm does not reap the programs it starts (`flxp <defunct>` zombies under :1's luxwm, from Run or a key binding):
  it ignores SIGCHLD only when a config file was found; a SIGCHLD handler with waitpid(-1, WNOHANG).
- 2026-11-01 msstyles window shape: only leading/trailing alpha-0 runs of a caption row are cut (chaninja, dzbio, mxmqj, octane keep
  black inside); XP's region is every opaque pixel of CAPTION (GetThemeBackgroundRegion): several rectangles per row.
- 2026-11-13 Click to focus grabs buttons 1-3 on every client always (GrabModeSync, ReplayPointer): a round trip per click, also
  on the focused window; if that ever shows, grab only on unfocused windows (dwm's way).
- 2026-11-12 The Alt+Tab switcher's geometry is ReactOS appswitch.c's, unmeasured: VM shots of XP's and 4074's (classic and
  Luna/Jade, 3 and 9 windows) to compare (docs/LUXWM.md "Task switcher").
- 2026-11-14 No help button (?) for a window with WS_EX_CONTEXTHELP, and no disabled minimize button for one with maximize only.
- 2026-11-14 A message box and a property sheet show an icon in the caption; XP's have none (WS_EX_DLGMODALFRAME / DS_MODALFRAME):
  wux has to say so (no _NET_WM_ICON is not enough: luxwm then draws its default).

## Themes and the import
- 2026-11-01 RealAero 0.3 moved the Explorer plates' header lines up 3 rows (76/77, not 79/80): realaero's explorer_rows /
  max_explorer_rows fit pre-0.1, so under 0.3 the header loses its lines (values per release, or fit to 0.3).
- 2026-11-01 lhdebaml cannot decode RealAero 0.3's patched WCPClient.dll desktopaurora.baml (34720 bytes, "BAML 2004: bad record
  0x0 at 0x84b8"); BetaWiki says the package's BAML is in the correct format.
- 2026-11-01 Aero patches other than RealAero (twiwmtb-aero) borrow realaero's frame geometry: no caption-button pill, the white
  maximised caption text on light glass; fit when a 4074 screenshot with that style exists.
- 2026-10-31 Aero vision's resources resolve into the research workspace ([elsewhere] in explain); the import should own them (check).
- 2026-10-31 The ReactOS styles' start panel user pane is a blank white band (no StartPanel UserPane art?): compare with ReactOS.
- 2026-11-01 lhde-import annotates every source's files author = microsoft (lhdetree.py's xput), ReactOS's and the Pexels photos
  too: a source ini key (author = reactos, ...) would say whose they are.

## Applications and file types
- 2026-12-13 flxp-startmenu (~0.34 MB) and mupf (~0.5-1 MB) grow with every theme round trip, not levelling off over 15 (plan/AURORA.md).
- 2026-12-13 mupf in aap's session: 154 MB after 14 days, 263 MB (peak 361) after 11, with a 64 MB store; luxfind 298 MB anonymous
  after 84 minutes. One sample each, not yet a leak: sample them over days.
- 2026-11-16 roles.ini's pdf role hands its PostScript, EPS and DjVu types to the role's program whatever it opens: mupf (and
  mupdf before it) open neither; the role wants a per-type fallback to a program that claims the type.
- 2026-11-16 mupf: before its window is shown the view's client width reads 37519616 (MUPF_TRACE's first `view` lines, from
  layout_chrome on the unsized frame); harmless, the size is right once mapped, the cause not looked for.
- 2026-11-16 lhde-firefox, glass themes: [extend_frame] is fixed, so the menu bar, shown (Alt), pushes the tab row below luxwm's glass
  (the caption's colour behind it then) and lies in the glass without luxwm's side lines; luxwm could follow _NET_WM_OPAQUE_REGION.
- 2026-11-16 lhde-firefox's Longhorn navigation: Back, Forward and the star keep the active art in an inactive window (flxp takes the
  style's Inactive variants, Jade's InactiveTravelBack); Firefox's CSS can switch on :-moz-window-inactive.
- 2026-11-17 lhde-firefox's Longhorn navigation: hot or pressed, the big travel pair shows the top of its drop-down's frame cut at the
  band's foot (rows 33..43 of the art; the band ends where the drop-down begins); flxp shows the whole drop-down.
- 2026-11-16 lhde-firefox: the search box's engine button (Firefox 160's moz-button .searchmode-switcher) keeps its grey pill; neither
  ::part(button) nor --button-background-color from userChrome.css reaches it (Firefox 4's engine icon sat on the field).
- 2026-11-17 lhde-firefox, ff4 look: the address squares its right corners for reload by DOM adjacency
  (#urlbar-container:has(+ #stop-reload-button)); with another item between them in the layout, reload still follows the
  address by flex order but the corners stay round.
- 2026-12-13 mupf.ini starts with its header sentence without a comment mark (mupf.cpp passes lhde_ini_header text without
  "; "), a line that is neither a key nor a section.

## Catalogue
- 2026-11-16 luxfind: the Properties sheet on a root that cannot be reached is refused (its General page stats the file); the
  Metadata page alone could run on the catalogue's values (a PropertiesOptions flag that leaves the file alone).
- 2026-11-16 luxfind: thumbnails come from the files (thumbview), not from the catalogue's thumbs table, so a root that cannot be
  reached shows icons; the results of such a root are marked IsPending to keep the worker off them.
- 2026-11-16 luxfind: Win+F (luxwm's exec) looks in every root, not in the active Explorer's folder; that needs the folder from
  the active window (a property flxp would publish).
- 2026-11-15 lhde-cat: relations cannot be confirmed from the command line; resolve applies every conflicting op, not the winner only.
- 2026-12-13 lhde-cat find --path-re: a literal run found in a directory's path takes in every row under it, gathered and sorted
  before the first row comes (`^src/.*\.c$` 830 ms for the first page on vishnu); walking the matching directories' subtrees
  would let a limit stop early.
- 2026-12-21 lhde-cat show PATH resolves PATH on this machine first, so a path under an offline root that does not exist here
  is refused ("No such file or directory") although the catalogue has it.
- 2026-12-21 import-du: an empty directory's line looks like a file's and is recorded as kind f (du -a does not say); a later
  index puts it right, an offline root keeps it.

## FreeBSD
- 2026-11-14 The battery is the sysctls' sum: no model, capacity or per-battery rows in the power flyout (ACPIIO_BATT_GET_BIX /
  GET_BST on /dev/acpi, group operator, would give them).
- 2026-11-14 FreeBSD 15's inotify may give no IN_ATTRIB for a watched folder's entries, so changed attribute columns wait for F5;
  a per-file watch or a ctime poll of the shown rows (check).
- 2026-12-24 `sudo gmake install` in a tree built for another PREFIX rebuilds flxp/shell/config.o (DATADIR is compiled in) and
  relinks as root: soma's ~/src/lhde had 119 root-owned objects and the next gmake failed (EPERM). Install could refuse instead.
- 2026-12-24 headless/activation.sh fails on soma under aerovision in 3 runs of 4 ("luxwm painted the frame before the header
  said it follows", switch 2 or 4; jade4074 and slate4074 pass): likely lhnav's header past ACTIVE_WAIT_MS (200) there (check).
- 2026-12-24 headless/measure.sh failed once in soma's full gmake check (no luxwm or picom row: their DISPLAY not found in
  `procstat -e -a`, the X server found by its arguments) and passed in 7 runs alone, under gmake too; not reproduced.

## Tests
- 2026-11-14 The headless tests' luxshell runs `pactl subscribe`, which autospawns pulseaudio where it is installed but not running:
  it writes ~/.config/pulse into the scratch HOME and lingers; set PULSE_SERVER to nothing or stop it.
- 2026-11-15 slowpath.sh covers the Icons view sorted by Name only: the once-only re-sort of a size or date sort and the Details
  columns filling in on a network folder have no test.
- 2026-11-16 The lab's picom (xrender, picom-glass.conf's use-damage = false) holds Xvfb 65-120 ms a frame repainting the whole
  screen with blur: a wux program no longer waits for it (16 ms autoscroll steps), but what reaches the lab's screen comes at
  ~10 frames a second, and its glx backend on Xvfb does not show an ARGB window's new contents at all. The real session's
  picom glx frame time during a scroll (blur re-done over the whole screen each frame) is unmeasured; if mupf's autoscroll is
  still uneven there, time picom's frames (its --log-level=debug) before touching picom-glass.conf.
- 2026-11-17 slowpath-ui.sh's hang case failed once in make check (2026-11-16) with "no list of 26": flxp was already gone at its
  start (`kill: No such process`), no core file left, so killed or its X server gone; not reproduced in 34 runs under load. It now says how.
- 2026-11-16 mupfheader.sh's behaviour part (MUPFHEADER_BEHAVIOUR) assumes the flxp header: under aerovision (lhnav draws it)
  no `lhheader crumb` lines are traced, so its drop-down, Back and first-segment checks fail (3 FAILs); slate4051, the default, passes.

## Repository
- 2026-11-14 Publish the free pack: a GitHub release tagged `resources` with lhde-resources-free-4.zip (built 2026-12-25, ~/.cache/lhde-packs, sha256 in share/sources/free-pack.conf) (FREE_PACK_URL's default,
  FREE_PACK_SHA256 its hash).
- 2026-12-25 session/lab.sh stop kills Xvfb with -9, leaving /tmp/.X<n>-lock and the socket behind: the next Xvfb on that display
  refuses it ("in use by another X server") and make check's tests on it fail (clipboard, modkeys, fullscreen on :97); its list lacks luximport.
- 2026-11-16 tests: headless/menus.sh failed once in a full make check while two other builds ran on the machine (which check: not in the kept tail of the log; passed four times alone afterwards): likely a timing window in the desktop-submenu case (hover delays under load).
- 2026-12-28 GhostBSD 26.3 (shakti, XLibre, the first headless run there): three scripts fail that pass on FreeBSD 15.2 and Linux: measure.sh finds no row for luxwm or picom (process discovery by DISPLAY in the environment: procstat -e or ps differ on GhostBSD), alttab.sh "centred: expected 333 338 got 461 466" (the switcher is centred on a different width: Xvfb/XLibre screen geometry or Xinerama answer), thumbsmem.sh ("25 of the 30 PDF pages made": the PDF thumbnailer there is slower or missing pages within the bound; mupdf-tools or poppler-utils absent on shakti?). Everything else passes there, the 292 frame renders identical.
