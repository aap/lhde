# The aurora in flxp's task band

Status: measured and designed (2026-12-13); the measuring tool (tools/lhde-measure) and the demo's sprite player
(`aurorademo --sprites`) are in, nothing of the band is built. Step 0, the compositor's cost on real hardware, waits for a run
on aap's session (the command is below) and decides the default. See plan/STATUS.md.

The last piece of the PDC 2003 4050 demo: the moving aurora behind the content of 4051's task band (flxp/explorer/taskpane.cpp).
What is there now: `taskpane_background = aurora` paints one still frame of the demo's own pre-rendered loops (resources/demo,
which no import recipe makes; docs/BUILDING.md), and examples/aurorademo plays 4074's vector "APPA" (jade.msstyles
PreviewPane.AURORA, 50 paths, 12 animations, read from the user's tree by lhde-import into generated/aurora/). 4051 itself has
no aurora: its band is a flat edge-centre-edge gradient (lh4051-194113.png, the purple Pictures band). The demo's loops cannot be
played (not imported, their frame count unknown); the vector scene can, and it is the one this plan puts in the band.

## Measurements

Machine: i7-1185G7 (4 cores, 8 threads, a laptop: BAT0 and AC are present, it was on AC, charging at 94 %), the lab on :97
(Xvfb 1280x800, luxwm, picom), slate4051. CPU is % of one core from /proc/PID/stat deltas, wakeups/s are the scheduler's
timeslices over all threads (/proc/PID/task/*/schedstat), memory from smaps_rollup and the [heap] mapping. Xvfb's glx is
llvmpipe, so picom's glx numbers below are CPU spent on what a GPU would do: they show the size of the work, not its cost on
real hardware. Each run is 20-22 s after 3 s of warm-up; repeated runs agree within about 20 % (the CPU's clock varies).

### The aurora as it is (examples/aurorademo)

How it draws: every frame repaints the whole window from the vector scene with cairo (image surface, 50 filled paths with
linear gradients, source-over), then copies the back buffer to the window through cairo-xlib (MIT-SHM). By default it splits
the frame into one horizontal band per CPU (8 threads, created anew every frame); each band rasterises the whole scene clipped
to its rows. The clock is one monotonic time and every animation is a pure function of it (`anim(a, t)`): the scene can be
stepped at any rate, paused and resumed, and a still frame is just a time. The whole loop repeats every 120 s (the slowest
animation, 60 s auto-reversed). The demo never stops on its own: minimized or unmapped it keeps rendering.

Drawing alone, offscreen (`aurorademo -b`, one thread, ms per frame):

| size | ms/frame |
| --- | --- |
| pane 780x126 (the band of a default 780x520 flxp window, measured in the lab) | 3.8 - 5.5 |
| pane 1280x126 (a maximised window on the lab's screen) | 5.3 |
| pane 1920x126 | 6.6 |
| pane 1280x246 (the band dragged to its tallest) | 10.8 |
| pane scene stretched to the whole 780x520 window | 17 |
| desktop scene 800x600 / 1920x1080 | 29 / 113 |

Threads buy latency, not work: at 780x126 one thread costs 5.5 ms of CPU per frame, eight threads 10.9 ms (2.9 ms wall).

Running at 30 fps in the lab (aurora = the demo; picom xrender unless said; fps measured by the demo, 30.0 in every row
but the last size):

| case | aurora CPU | aurora wakeups/s | picom CPU | X server CPU |
| --- | --- | --- | --- | --- |
| 780x126, as shipped (8 threads) | 26.8 % | 98 | 0.8 % | 21.0 % |
| 780x126, one thread | 11.5 % | 64 | 0.8 % | 19.5 % |
| 780x126, one thread, 15 fps | 6.0 % | 31 | 0.45 % | 9.9 % |
| 780x126, one thread, no compositor | 11.8 % | 61 | - | 0.3 % |
| 780x126, one thread, picom glx (llvmpipe), nothing else on screen | 14.2 % | 69 | 52.6 % | 1.6 % |
| 780x126, one thread, aero4074 desktop (sidebar, Explorer, mupf), picom glx | 17.4 % | 81 | 500 % | 1.7 % |
| the same at 15 fps | 5.9 % | 30 | 219 % | 0.8 % |
| 1280x126, one thread | 16.1 % | 66 | 0.8 % | 30.0 % |
| 780x520 (whole window), one thread (29-29.7 fps) | 64.5 % | 76 | 1.0 % | 41.4 % |
| 780x126 minimized | 11.9 % | 61 | 0 | 0.1 % |
| 780x126 unmapped | 12.4 % | 60 | 0 | 0.1 % |
| 780x126 paused (SIGUSR1 in the measuring copy) | 0 | 0.9 | 0 | 0 |

Memory over 10 minutes at 780x126, 30 fps, as shipped, sampled every 30 s: the demo's RSS 6900 kB, anonymous 1364 kB, heap
124 kB at every one of the 21 samples; picom (6320 kB) and Xvfb (75724 kB) flat too. **No leak.**

What the table says:
- The drawing is the smaller half. Without a compositor the X server's share is 0.3 %; with one, every aurora frame makes picom
  repaint **the whole screen** (session/picom-glass.conf has `use-damage = false`, for picom 13's missed-repaint bug), blur
  included. Under xrender that work lands in the X server (20 % at 30 fps), under glx in picom (on hardware: the GPU). On the
  full aero4074 desktop the llvmpipe number, 500 %, is the measure of that work: a 30 fps pane means 30 full-screen blurred
  recomposites a second. That is the APPA-style risk, and it is the compositor's, not the aurora's.
- Rate is linear: 15 fps halves everything, the drawing, the wakeups and the compositor.
- Size matters through the area: the band is cheap (126 rows), the whole-window aurora is not (17 ms a frame).

### The aurora as sprites (`aurorademo --sprites`)

Every animation in the pane scene is an X translation applied last to a layer, or an opacity; so the scene is 13 runs of
consecutive layers that move together (3 static runs at the bottom go into the base, two "Lights" groups of 7 and 8 layers
ride one translation each, the curtains fade and slide one by one). Rendered once at window scale into premultiplied ARGB
sprites wide enough for their travel, a frame is one base copy plus one composite per run at its offset and opacity:

| size | vector, 1 thread | sprites, bilinear offsets | sprites, whole-pixel offsets | sprite cache (full-width sprites) |
| --- | --- | --- | --- | --- |
| 780x126 | 4.1 ms | 1.1 ms | 0.27 ms | 5.2 MB |
| 1280x126 | 5.3 ms | 1.7 ms | 0.47 ms | 8.5 MB |
| 1920x126 | 6.6 ms | 2.7 ms | 0.71 ms | 12.8 MB |
| 1280x246 | 10.8 ms | 3.5 ms | 1.25 ms | 16.7 MB |
| 780x520 | 17 ms | 4.9 ms | 1.7 ms | 21.5 MB |

Against the vector render: at an offset of zero the largest channel difference is 4 levels; moving, 20 (bilinear) or 37 (whole
pixels), on the thin curtains' anti-aliased edges, invisible in motion. The cache was measured with every sprite as wide as the
scene; cropped to their content (the curtains are 7-56 scene px wide) it is about five band-sized surfaces, ~2 MB at 780x126.
The sprites are rebuilt only on a resize or a folder-colour change (the vector cost once, 4-11 ms).
`aurorademo --sprites -b 400 --size WxH` is this player with bilinear offsets (examples/aurorademo.c): 0.98, 1.63, 2.65, 3.35
and 4.64 ms a frame at the five sizes above, a build of 5.6-24 ms, 12 runs, the same cache; against the vector frame the
largest difference is 4 levels at scene time 0 and 24-30 moving (RMSE 0.3 %).

### The desktop as a whole

The lab session: luxwm, luxshell (Avalon taskbar, sidebar with Quick Launch, the analog clock and the power tile),
flxp-desktop, flxp-startmenu, one Explorer window (an empty folder, slate4051's 4051 band), mupf with a 41-page PDF. Under
slate4051 luxshell stops picom (composition auto, no glass), so the slate rows have no compositor; that is what a slate session
runs.

Resident memory (kB) and idle CPU over 10 minutes, nothing touched:

| process | RSS 0 min | RSS 5 min | RSS 10 min | CPU | wakeups/s |
| --- | --- | --- | --- | --- | --- |
| luxwm | 33144 | 33144 | 33144 | 0 | 0 |
| luxshell | 22644 | 22708 | 22728 | 0.27 % | 36.6 |
| flxp-desktop | 64636 | 64636 | 64636 | 0 | 1.0 |
| flxp-startmenu | 42040 | 42040 | 42040 | 0 | 0.7 |
| flxp (Explorer) | 93064 | 93064 | 93064 | 0.02 % | 7.9 |
| mupf | 68056 | 68056 | 68056 | 0 | 0 |
| Xvfb | 93072 | 93080 | 93084 | 0.18 % | 7.9 |

Flat but for luxshell's 84 kB. Total resident ~420 MB without the X server's share, most of it the programs' own decoded art
(flxp's heap 35 MB, flxp-desktop's 27 MB) and libraries; no process grows while idle.

The same desktop with picom running (picom restarted by hand under slate4051, xrender): **Xvfb 40.8 %, picom 134 wakeups/s**;
with luxshell stopped (SIGSTOP) Xvfb 0.9 %. Under aero4074, where luxshell itself starts picom (glx): **picom 31.7 % idle, 795
wakeups/s**; with luxshell stopped 1.0 %. The cause is the power tile's charging pulse (luxshell/tiles/power.lua: a 125 ms
timer while charging on AC) and the clock's second hand (1 s): nine changes a second, each a full-screen recomposite. That is
an APPA-style cost the desktop already pays today on a charging laptop under a glass theme (plan/BUGS.md).

Under the workload (RSS in kB, each measured idle after its step; the steps ran in this order):

| step | luxwm | luxshell | flxp (Explorer) | flxp-desktop | flxp-startmenu | mupf | Xvfb |
| --- | --- | --- | --- | --- | --- | --- | --- |
| before | 39516 | 26812 | 93412 | 58824 | 48032 | 99084 | 93936 |
| 20 Explorers opened and closed | 39516 | 28080 | 93412 | 58824 | 48032 | 99084 | 93936 |
| the 2000-item folder paged through | 39516 | 28816 | 93396 | 58808 | 48016 | 99068 | 94708 |
| 5 theme round trips (slate4051 ⇄ slate4074) | 42464 | 29008 | 93840 | 61852 | 48184 | 99016 | 87860 |
| 5 more | 42464 | 29048 | 93768 | 61852 | 49852 | 101832 | 87880 |
| 5 more | 42464 | 29052 | 93772 | 60996 | 51544 | 107208 | 87884 |
| 4 x 200 focus changes (Explorer ⇄ mupf) | 42464 | 35360 | 93772 | - | - | 107208 | 92316 |
| 20 more Explorers | 42464 | 35876 | - | - | - | - | 94000 |
| 4 x 200 more focus changes | - | 36812 | - | - | - | - | - |

luxshell per 200 focus changes: +0.9, +2.8, +2.0, +0.7, then +0.3, +0.4, +0.2, +0.1 MB: levelling off. The baselines are higher
than the idle table's because a first, partly failed workload ran in between (20 Explorers, the folder, one theme round trip):
it raised luxwm 33 -> 39 MB and mupf 68 -> 99 MB once. The folder: 2000 copies of one 1024x768 JPEG, paged through 120 pages
in Icons and Details; the paging Explorer stayed at 96.5-97.0 MB. Thumbnails were not drawn in the lab copy (the type icon
showed; the cause was not found), so the thumbnail cache's bound is not covered by this run.

What would grow over weeks: flxp-startmenu (~0.34 MB) and mupf (~0.5-1 MB) per theme round trip, not levelling off over 15
(a leak each, small; plan/BUGS.md); nothing on idle. luxshell grows from 29 to 37 MB under the focus changes and levels off
(the allocator or Lua's collector; not a leak by this run) and by 1.3 and 0.5 MB for each 20 Explorers (its taskbar buttons).
luxwm and the X server held through 40 Explorer windows; luxwm's 3 MB came with the first theme round trips and stayed.

The real session: display :0 runs fvwm2 (not lhde) since 18 days, so there is no long-running luxwm, luxshell or picom to read.
Its lhde programs, read through /proc:

| process | elapsed | RSS | anonymous | heap | peak (VmHWM) |
| --- | --- | --- | --- | --- | --- |
| mupf (a PDF) | 14 days | 154 MB | 147 MB | 36 MB | 170 MB |
| mupf (a PDF) | 11 days | 263 MB | 254 MB | 50 MB | 361 MB |
| luxfind | 84 minutes | 298 MB | 275 MB | 31 MB | 298 MB |

mupf's store is capped at 64 MB (apps/mupf/engine_native.cpp STORE_MAX), so most of its 150-250 MB is outside the store and
outside the heap (mmapped allocations: rendered pages or tiles); luxfind holds 275 MB anonymous after 84 minutes. Neither can be
called a leak from one sample; both are worth a look (plan/BUGS.md).

Power: there is a battery here, but it was on AC, so the proxy is the idle wakeups and CPU above. Idle the desktop wakes about
55 times a second, 37 of them luxshell (the clock tile's 1 s timer, the power tile's 8 Hz pulse while charging, the tray), 8 the
Explorer (a timer of ~8 Hz, 13 after focus changes: not found), 8 the X server; the compositor adds a full-screen repaint for
each of luxshell's changes. The aurora as shipped adds 98 (eight threads) or 64 (one) at 30 fps, 31 at 15 fps, 1 paused.

## Design

### What the band shows
The pane scene's aurora behind the band's content, as the demo: the band gradient (the folder type's edge-centre-edge) at the
bottom, the aurora over it, the band's own content (count or selection, preview, metadata rows, tasks, "more") on top,
unchanged. The folder type picks the colour (the demo's hue swap of #5190DA). The vector scene is 1080x160 stretched to the
band as Explorer stretched it; at the band's 126 rows it is squeezed by 0.79 vertically (4074's pane cell was 148), a choice
to check against 4074 screenshots when one with a pane at 126 rows exists.

### How it is drawn
- **Sprites, not vectors, per frame**: the scene is split into runs by animation signature and rendered once into ARGB sprites
  at the band's size (cairo, the vector cost once: 4-11 ms); a frame is a base copy and ~12 composites at offsets (1.1 ms at
  780x126 with sub-pixel offsets, 0.3 ms at whole pixels). Rebuilt on a resize of the band (after the drag ends; during a drag
  the last frame stretched) and on a folder colour change.
- **In the band's own back buffer**, no child window: the band is opaque in every theme (taskpane.cpp blits an opaque bitmap;
  the extended frame ends above the command bar), so picom sees only damage to the window, nothing to treat separately. The
  band's content is drawn once into a premultiplied ARGB overlay and redrawn only when it changes (selection, hot item,
  resize); a frame is aurora + overlay into the band's rectangle and a present of that rectangle (wux marks it; MIT-SHM). The
  overhang window (the preview hanging over the list) does not animate. Should a glass theme ever extend the frame over the
  band, the aurora is what lies behind the glass (drawn on the plate, the overlay over it) and the same split holds.
- **One thread.** Threads double the CPU for the same frame; the sprite frame is too short to split.

### At what rate
- The scene moves slowly: at 780 px the two light groups travel 6 and 13 px a second, the curtains 7-20 px in 3-4 s while
  fading. 15 fps moves them under a pixel a frame. **Default 15 fps, capped at 20** (`taskpane_aurora_fps`, 5..30); the demo's
  30 is not needed for this motion and doubles the compositor's work.
- Scene time advances only while animating: a paused aurora resumes where it stopped, a still frame is the scene at that time.

### When it stops (a still frame, no timer, no wakeups)
- The window is not the active one (the demo is a foreground effect; a taste choice: 4074's behaviour is unknown).
- The window is minimized, unmapped, or the band is hidden or compact (48 rows).
- On battery: `lhde_hw_battery()`'s `ac == 0`, followed through `lhde_hw_battery_fd()` events.
- The setting: flxp.ini `taskpane_aurora = 0 | 1 | auto` (auto, the default once step 0 is done: animate when active, visible,
  expanded and on AC; 1: whenever visible; 0: the still frame of scene time 0). It applies with `taskpane_background = aurora`;
  the menubar background has no aurora.
- wux does not know yet when a window is minimized or unmapped (IsIconic always FALSE, no Unmap/Map or `_NET_WM_STATE_HIDDEN`
  events reach the program): a small wux addition, the first thing step 1 needs.

### The budget
Per Explorer window with an animating band at 780x126, 15 fps: drawing ≤ 2 % of one core (1.1 ms x 15 plus the overlay
composite), ≤ 20 wakeups a second, ≤ 4 MB of caches (sprites cropped, the overlay), nothing when stopped; only one window
animates at a time (the active one). Not budgeted, because it cannot be measured headless: the compositor's full-screen
recomposite per frame under the glass themes (15 a second). That is step 0.

### The player as a component
- The scene comes from the user's tree at run time, not from a header compiled in: an installed flxp must not carry 4074's
  numbers. lhde-import writes a flat table beside the JSON (tools/lhdeaurora.py gains a `table` output: one line per layer,
  its path, steps, paint and animation references) under generated/aurora/, found through liblhde as `aurora/previewpane-4074.tbl`;
  no scene imported: no aurora, the still background as now.
- `flxp/aurora/` (the wux side owns flxp): `aurora.h` with `aurora_load(path)`, `aurora_build(scene, w, h, tint)` (the sprites,
  cairo, once), `aurora_frame(sprites, t, uint32_t *bits, stride)` (plain C over a premultiplied DIB, no cairo per frame), and
  `aurora_free`. cairo becomes a dependency of flxp's link (luxwm, luxnav and luxshell already have it); the per-frame path
  needs none of it.
- examples/aurorademo becomes a client of the same code (its vector path kept as `-v` for comparing), so the example and the
  band cannot drift; the folder colour table moves out of aurorademo.c into the player, which settles the
  question of the extracted colour table (Aurora.c_rgColorMap; STATUS.md "Decisions": it stays until the aurora goes into flxp).
- taskpane.cpp: a WM_TIMER at the chosen rate while the conditions hold, the overlay split described above.

## Steps
0. Measure the compositor on real hardware: on aap's session (glx, the GPU) run aurorademo at 780x126 and 15/30 fps beside a
   glass-themed desktop and read picom's CPU and the GPU's busy time, also with the power tile pulsing; decide whether `auto`
   animates under glass by default. If the full-screen repaints are what costs, the fix is in picom's config (damage-based
   repaints with the missed-repaint workaround luxshell already has for menus), not in the aurora. The tool and the run are
   below ("Step 0 on aap's session").
1. wux: minimized / mapped state to programs (IsIconic, a message on change).
2. tools/lhdeaurora.py `table` output and lhde-import's recipe writing it; the loader.
3. flxp/aurora: build and frame; aurorademo on it; a headless test comparing a sprite frame with the vector frame (max error
   bound) and timing a frame (fails above 3 ms at 780x126).
4. taskpane.cpp: the overlay split, the timer, the stop conditions, the setting; docs/USAGE.md's task band keys.

## Step 0 on aap's session

`tools/lhde-measure` (docs/USAGE.md "Measuring the desktop") samples the session's processes on a display and prints CPU,
memory, wakeups and GPU engine time per process, the repaints a second that picom presents (an XDamage listener on its overlay
window) with picom's and the X server's CPU per repaint, and the battery's watts; `--workload aurora WxH` runs aurorademo over
the desktop meanwhile. What it can read here (the i7-1185G7, Iris Xe, i915): the per-process GPU column works for your own
processes (`/proc/PID/fdinfo`'s `drm-engine-render`, checked on Firefox's DRM client), so picom's GPU time is readable, and the X
server's when Xorg runs as aap (startx without a setuid Xorg; the root Xorg of :0 reads `?`); `intel_gpu_top -J` is refused (no CAP_PERFMON,
`perf_event_paranoid` = 2), so the whole GPU's busy time is not; RAPL is root-only; the battery's rate reads 0 on AC.

The lab with the tool (20 s each, 1280x800 Xvfb, CPU % of one core; aurora = `--workload aurora 780x126`, one thread):

| case | aurora | picom | X server | repaints/s | per repaint |
| --- | --- | --- | --- | --- | --- |
| luxwm + picom xrender, idle | - | 0 | 0 | 0 | |
| the same, aurora 30 fps (vectors) | 11.6 % | 0.8 % | 19.8 % | 30.0 | X 6.6 ms |
| aurora 15 fps (vectors) | 6.1 % | 0.3 % | 10.0 % | 15.0 | X 6.7 ms |
| aurora 15 fps, sprites | 1.8 % | 0.4 % | 10.4 % | 15.0 | X 7.0 ms |
| aurora 30 fps, sprites | 3.5 % | 0.8 % | 19.8 % | 30.0 | X 6.6 ms |
| luxwm + picom glx (llvmpipe), aurora 30 fps | 11.8 % | 52.1 % | 1.4 % | 30.0 | picom 17.4 ms |
| aurora 15 fps (vectors) | 5.8 % | 26.1 % | 0.8 % | 15.0 | picom 17.4 ms |
| aurora 15 fps, sprites | 1.8 % | 25.8 % | 0.7 % | 15.0 | picom 17.2 ms |
| aerovision desktop (luxshell, flxp-desktop, an Explorer), glx, idle | - | 7.2 % | 0 | 1.1 (the clock) | picom 66 ms |
| the same, aurora 15 fps | 5.9 % | 106 % | 0.9 % | 16.1 | picom 66 ms |
| the same, aurora 15 fps, sprites | 1.8 % | 106 % | 0.9 % | 16.2 | picom 66 ms |
| the same desktop, xrender, idle / aurora 15 fps | - / 6.3 % | 0 / 0.6 % | 7.0 / 75.3 % | | |

They agree with the tables above within noise (11.5 / 0.8 / 19.5 and 14.2 / 52.6 / 1.6 measured by hand). Every aurora frame
is one full-screen repaint (the damage count is the demo's rate), and its cost is the compositor's: the sprites take the
demo's own share from 5.9 to 1.8 % and leave picom's untouched. The GPU column is `-` in the lab (llvmpipe has no DRM client).

**The run.** In a terminal of the lhde session started with `lhde-session start` on tty2 (on AC, the battery full or not
charging so the power tile does not pulse; then once more charging, for the pulse), from the source tree after `make -j4`:

```
lhde-session theme aerovision     # with the session already running on :1 (lhde-session start from a console login on tty2); the control commands fail with "unable to open display :1" otherwise
build/bin/flxp ~ &                  # one Explorer at its default 780x520, left alone; nothing else moving
tools/lhde-measure --seconds 120 --json /tmp/m-idle.json
tools/lhde-measure --seconds 120 --workload aurora 780x126 --fps 15 --sprites --json /tmp/m-a15s.json
tools/lhde-measure --seconds 120 --workload aurora 780x126 --fps 30 --json /tmp/m-a30.json
```

and the second and third again unplugged, for the watts (`battery: discharging at ... W`; compare with an idle run unplugged).

**What decides `auto` under glass** (proposed; `auto` already stops on battery, so the watts decide only whether `1` needs a
warning in the settings): at 780x126, 15 fps, sprites, against the idle run of the same minute,
- picom's GPU % rises by at most 15 points (the render engine's time; 15 full-screen recomposites a second),
- picom's CPU by at most 3 % of one core and the X server's by at most 2 %,
- the session total (the aurora included) by at most 5 % of one core,
- unplugged, the discharge rate by at most 1 W (`1` without a warning; above it the setting says what it costs).
If picom's numbers fail and the aurora's pass, the next thing is picom's config (a copy of picom-glass.conf with
`use-damage = true`, run the same way), not the aurora; if both pass, `auto` animates under glass and slate alike.

## Is it reasonable now
Yes, with the sprite player and the stop rules: 1-2 % of one core and ~20 wakeups a second while the active window's band is
on screen, nothing otherwise, a few MB, no growth (the 10-minute run is flat). The demo as it stands is not the thing to embed
(27 % of a core at 30 fps with eight threads, still rendering when minimized). The risk is the compositor: under glass every
frame is a full-screen blurred repaint, which in the lab costs more than the aurora itself by an order of magnitude, and the
desktop already pays it nine times a second for the power tile and the clock. Step 0 measures it on the GPU before `auto`
turns the aurora on under glass; under slate4051 (no compositor) nothing stands in the way.
