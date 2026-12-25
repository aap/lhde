# Theming without Microsoft files, and a theme installer

Status: the free baseline is in (the ReactOS import and the free pack with the Pexels photos, every theme resolved against it by
`make check-free`; docs/THEME-FORMAT.md section 6, docs/USAGE.md "Getting the Windows resources"), and so is the installer
(section 3: luximport, docs/USAGE.md "Installing Windows files"); section 1's nothing-imported points and section 3's adding
of theme files and frame-set recipes are open. The smaller theme gaps are in plan/BUGS.md. See plan/STATUS.md.

aap (2026-10-31): a fully working desktop without any Microsoft resources, with free Wine/ReactOS fallbacks for everything
(except maybe the Longhorn-specific parts; we'll see): that probably means classic mode, but there may be free msstyles around.
Then a graphical theme installer: something that provides the base shell files/resources of the OS and a way to add new themes.
A test for wux; inspiration: 3683's (broken) Avalon settings dialog, and what Vista made of it.

## 1. The desktop with nothing imported (the baseline)
aap: Wine's icons have no resource ids, ReactOS's do: an all-ReactOS-compatible mode. The ReactOS source and the free fallback
chain are in; a desktop with only ReactOS imported is the free baseline. Left:
* With nothing imported at all (not even ReactOS): Marlett's glyphs come out as letters unless the system has Wine's Marlett;
  ship or fetch it, or draw the glyphs (luxwm had bitmaps that were bit-exact at 16x14); a fontconfig alias set for Tahoma /
  Microsoft Sans Serif without an import.
* Cursors: an X cursor theme in XP's shapes (free ones exist); ReactOS's are user32.dll resources. (wux already takes the X
  cursor theme's shapes.)
* Sounds, wallpaper: a generated classic wallpaper (the teal), none for sounds.

## 2. Free visual styles
* Community XP styles: licences vary; the installer can import any .msstyles the user has (`lhde-import --style`,
  `lhde-import --styles DIR` exist).

## 3. The theme installer (a wux program)
In: `luximport`, the Install Windows Files wizard (an XP Wizard97 installer, apps/luximport; Display Properties > Appearance >
Install...), over `lhde-import --inspect FILE --json` (what an ISO, WIM, Windows directory, pack, style or zip of styles holds
and which themes it makes available or complete, judged by `lhde-theme explain` over an overlay of the tree as it would be),
`--only`, `--progress`, `--remove`, `--fetch-free` and `--list --json`; the two packs a user carries are `lhde-pack --free` and
`lhde-pack --everything`. Left:
* Adding a theme file or a frame-set recipe from the wizard (today: a style comes with its bare-style theme; a theme for it is
  Display Properties' Save As).
* The free pack's release (plan/BUGS.md "Repository"): until it is published the wizard's download reports the 404.
* The 3683 Avalon settings dialog / Vista Personalization look was not taken: XP's installer idiom matches Display Properties.
* lhde-theme dirs' view of the three trees in a window.
