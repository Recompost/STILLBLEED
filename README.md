# STILLBLEED

**STILLBLEED** runs *Illbleed* (Dreamcast, 2001, Crazy Games / SEGA) natively on
Windows. It is a static recompilation: the game's own SH-4 program is translated
to C and compiled for your PC, and the Dreamcast hardware around it (graphics,
sound, controllers, memory card) is reproduced by a native runtime. It is not
an emulator running a disc image, and it is not a remake: it is the original
game, with optional widescreen, higher resolution, a modern camera and
accessibility assists that you can switch on or leave off. A controller is
recommended.

> **Unofficial fan project.** STILLBLEED is not affiliated with or endorsed by
> SEGA, Crazy Games or any other rights holder. **No game data is included**:
> you need your own legally owned copy of *Illbleed* (USA). "Illbleed" and all
> other trademarks belong to their owners. It is provided **as is, without warranty of any kind: use it at your own risk**.
> See [DISCLAIMER.md](DISCLAIMER.md).

Current version: **v1.2.0** (see [CHANGELOG.md](CHANGELOG.md)).

**Machine-crafted, human-tuned.** STILLBLEED was built with AI doing the
translation and the engineering, and a person testing it on a real Dreamcast
and on PC and playing it through to the true ending. Every release passes an
automated release check (see [Test notes](#test-notes) for its limits).

## Built on real hardware measurements

Where documentation and emulators disagree, STILLBLEED takes its timing from a
real Dreamcast. We ran our own test discs on a console and measured its CPU
clock, the video refresh rate, the sound chip's behaviour and the CPU's exact
floating-point results. Because sound and picture run from the console's real
clocks, they stay in step instead of drifting apart, and the game's floating-point
maths matches the console bit for bit. The measurements, the test discs and how to
run them on your own console are in [docs/HARDWARE.md](docs/HARDWARE.md).

## System requirements

Measured on one PC: an Intel Core i7-6700K (4 cores / 8 threads, 2015) with
an NVIDIA GeForce RTX 3070, on Windows 11. The other graphics cards and
processors named below are estimates from those measurements, not tests.

**Minimum for full speed (60 frames per second):**

- **Windows 10 or 11, 64-bit.** It has been tested on Windows 11 only;
  Windows 10 should work but is untested. Linux, the Steam Deck (SteamOS),
  Proton and Wine have not been tried at all, so whether the game, its
  installer (`stillbleed-setup.exe`), the in-game updater and controllers
  work there is unknown. There is no native Linux version.
- **Graphics:** a GPU with **Vulkan 1.3**, on a current driver: NVIDIA
  GeForce GTX 750 / 750 Ti or GTX 900 series (2014) or newer, AMD Radeon RX
  400 series (2016) or newer, or Intel HD Graphics of a 6th-generation Core
  processor (Skylake, 2015) or newer. Older cards stop at Vulkan 1.2 and are
  not enough: NVIDIA GTX 600 / 700 series (other than the 750 / 750 Ti) and
  AMD Radeon HD 7000, R7 / R9 200 and 300 series and Fury. Only the RTX 3070
  has been tested.
- **Processor:** a 4-core CPU of about 3 GHz from 2015 or later. On the
  i7-6700K the game needs 5 to 7 ms of each 16.7 ms frame in the heaviest
  scenes measured, and still holds 60 frames per second when limited to 2 of
  its cores. Slower 4-core CPUs of that time (for example a Core i5-4590T or
  i7-4790) should be enough, but are untested.

These minimums are for the default picture settings (Auto internal
resolution, MSAA 4x). Higher settings cost much more GPU time: internal
resolution 4x and above, and SSAA above all (it multiplies the picture
again), are for high-end cards. At 4x with SSAA 2x (a 6826x3840 picture, more
than three times 4K) even the RTX 3070 drops to about 47 to 57 frames per
second, with crackling audio, in the busiest scenes. If the game slows down
or the sound crackles, lower these first (Settings > Display).

**Controller (recommended):** any Xbox-compatible (XInput) controller, rumble
included. Keyboard and mouse work too (rebindable keys, mouse look), but the
game was designed for a pad and its own menus don't take mouse clicks yet.

**Without a Vulkan 1.3 GPU** (older Intel graphics, a virtual machine, a broken
driver) the game switches to its software renderer by itself: a message says
so, and Settings > Display has a Renderer option. The software renderer draws
the picture on the processor. It is **experimental and not supported**: it is
there so the game still starts on such a PC, not as a way to play. On the
i7-6700K it runs 3D scenes at about 22 to 38 of the 60 frames per second
(roughly a third to two thirds of full speed; about 21 when limited to 4 cores
without Hyper-Threading), so the game runs slower than normal, and the
Settings screen is very slow with it (see [Test notes](#test-notes)). No
tested processor runs it at full speed.

**Also needed:**

- **Your disc:** *Illbleed* for Dreamcast, USA release (product T-46001N,
  version V1.002, dated 2001-03-21 in the disc header; Redump's "Illbleed
  (USA)"), as a disc image made from your own copy: `.gdi`, `.cue`/`.bin`
  (Redump) or `.chd`. Setup checks the header and every file, and refuses
  any other release.
  By default setup installs the game data from it (below), and the image is
  then no longer needed; you can also keep the game reading the image where
  it is.
- **Disk space:** about 30 MB for the release (a 15 MB download), 25 MB for
  the built game, about 1.2 GB for the installed game data (none if the game
  reads your image in place), and about 435 MB for the compiler and build
  cache (in `%LOCALAPPDATA%\STILLBLEED`). Setup offers to delete the cache
  when it is done: the game does not need it, and a later update then
  downloads the compiler again (86 MB) and takes about a minute longer.
- **First setup:** a few minutes (a little over 2 on an 8-core PC). It needs
  the internet once, to download the compiler (86 MB); later updates reuse it.

## Installing from your own disc

1. Unpack `STILLBLEED-v<version>-Windows-x64.zip` anywhere, for example in
   Downloads.
2. Start `STILLBLEED.exe`. The setup window opens (it follows Windows' light
   or dark mode):
   - **Before you install:** the disclaimer, shown once. Tick **I have read
     this, and I own a copy of Illbleed for the Dreamcast** and press
     **Next**.
   - **Install STILLBLEED:** choose your disc image and the **Install
     folder**. The default is `%LOCALAPPDATA%\Programs\STILLBLEED` (your
     own programs folder; no administrator rights needed). **Change...**
     picks another one. Program Files and the Windows folder are refused:
     STILLBLEED keeps its saves and settings in its own folder, which needs
     a folder you can write to. **Portable install** (unticked by default)
     makes no shortcuts and no Installed apps entry, and sets the install
     folder to the one you unpacked (STILLBLEED then stays there; **Change...**
     still picks another, for example on a USB drive). **Create a Start menu
     shortcut** is ticked, **Create a desktop shortcut** is not. Press
     **Install**.
3. Setup copies the release into the install folder (unless it is the folder
   you unpacked), then checks that the image is the supported USA disc, then checks every
   file on it against the original (a damaged or modified image is named
   and refused). It then translates the game's program to C, compiles it on
   your computer, starts it once without a window to check it, and installs
   it to `game\`. Then the game starts.

   **Install the game data** (the default) writes a sector-exact copy of the
   disc to `game\data\illbleed.sbd` (about 1.2 GB; it is read back and
   checked against its SHA-256 before use). The game reads that, so you can
   move or delete your disc image afterwards. **Keep using my disc image
   where it is** skips the copy; the image must then stay where it is. On
   the finish screen setup says which one is in use, and offers to free the
   build cache (default: keep). If the game data is ever deleted or damaged,
   the game says so; run `STILLBLEED.exe --setup` with your disc image to
   install it again. The repair needs the image (the data is what is
   damaged), so keep the image, or know where to get it again, if you delete
   it after installing. When the game itself is already built, setup only
   rewrites the game data and checks it: no compiler, no internet.
4. The last page says where STILLBLEED is installed and starts the game
   (**Launch STILLBLEED**, ticked). If you installed into another folder, it
   also says that you can delete the folder you downloaded (and its zip).
   For a portable install it says how to remove it: delete its folder.
5. From then on the Start menu shortcut, or `STILLBLEED.exe` in the install
   folder, starts the game directly (`game\illbleed.exe` works too).

**Uninstalling:** a STILLBLEED installed into another folder is listed in
**Settings > Apps > Installed apps** (publisher Recompost). **Uninstall**
there (or `STILLBLEED.exe --uninstall`) removes the game, its shortcuts and
the entry. It asks first whether to delete your saves and settings too: by
default they are kept, in `game\` in the install folder (`illbleed.ini`,
`saves\` with the memory cards and quick saves, and `bugreports\`), and the
last page says where. Installing into the same folder again picks them up.
It also offers to delete the build cache (`%LOCALAPPDATA%\STILLBLEED`). A
portable install has no entry: to remove it, delete its folder (copy
`game\saves` and `game\illbleed.ini` first to keep your saves).

**Installing a newer release over an install:** unpack it anywhere and start
its `STILLBLEED.exe`. Setup finds the installed copy and offers **Update the
installed copy** (the default): it copies the new release there and rebuilds
the game from your installed game data, keeping your saves and settings, the
same way as the in-game updater below. **Install a separate copy** installs a
second one instead (Installed apps then lists the newest one).

Nothing from your disc leaves your computer, and no game files are
downloaded. The game's icon (on `illbleed.exe`, its window, the taskbar and
Alt+Tab) comes from your disc too: setup takes the game's own VMU save icon
from it while it builds the game, so the release itself holds no game art.
If that fails, the game still installs and works, with Windows' default
icon (`game\logs\setup.log` says why). **Fast setup**
(`STILLBLEED.exe --setup --fast`) builds without link-time optimisation:
quicker on slow PCs, the game runs slightly slower.

**Updating:** in the game, **Settings > Help > Check for updates** asks
GitHub for STILLBLEED's newest release. If there is a newer one, it shows
the version and its release notes, with **Download and install** and **Not
now**. The download runs in the background while you play. Its SHA-256 must
match the `SHA256SUMS.txt` published with the release: if it doesn't, or
anything else is wrong (a redirect to another site, a size or TLS error, a
damaged zip), nothing is installed. **Install now and restart** closes the game
(settings are saved; progress since your last in-game save is not). A small
window then rebuilds the game from your installed game data with the new
release's setup (no disc check again when the data still verifies), checks
it, and starts it again. Your saves, quick saves, settings and bug reports are
kept. If any step fails, the version you had stays installed and starts again,
and `game\logs\update.log` says why. You can still update by hand: start the
new release's `STILLBLEED.exe` (see above), or, for a portable copy, unpack
the new release over the old folder and start `STILLBLEED.exe`. It rebuilds
from the disc image it used before, skipping what has not changed.

Nothing goes online unless you ask. Without the button, the game only checks
if you tick **Automatically check for updates** (offered unticked in setup and
on the game's first start; also in Settings > Help), and then at most once a
day, at start-up, in the background. A small notice says when a new version
is there. A check sends one request to `api.github.com` with the user agent
`STILLBLEED-updater/<version>`, and nothing about you or your PC. A download
fetches the release's `SHA256SUMS.txt` and zip from `github.com` (GitHub
redirects those to its download servers). Until STILLBLEED's release page is
published, the button only says so. If a launcher (RecompLauncher, Quiver)
installed the game, the launcher updates it and the button says that.

**RecompLauncher / Quiver:** the release has a `recomplauncher.json`, so the
launcher can install it, ask for the disc image and run the same setup
(its compiler and build cache then go in the launcher's data folder). The
launcher owns that copy: no install folder page, shortcuts or Installed apps
entry.

**Windows SmartScreen / antivirus warnings.** STILLBLEED is a free fan
project, and its programs are not code-signed, like most PC recomps. The first
time you start `STILLBLEED.exe`, Windows may say "Windows protected your PC".
Click **More info**, then **Run anyway**. Setup also runs a compiler on your
PC on purpose (that is how the game is built from your disc), which some
antivirus programs treat as suspicious.
- Check that your download is genuine: compare its SHA-256 with the
  `SHA256SUMS.txt` published with each release
  (`Get-FileHash STILLBLEED-v<version>-Windows-x64.zip` in PowerShell).
- Check the game setup built: the build is reproducible, so every install of
  a release from the supported disc gives a byte-identical
  `game\illbleed.exe`, whatever the folder or the PC. Setup compares it with
  the official SHA-256 and says **Your build matches the official build
  exactly** (also in `game\logs\setup.log` and, as `exe_matches_official`,
  in `game\build.json`). To check it yourself, compare
  `Get-FileHash game\illbleed.exe` with the SHA-256 in the release notes
  (`exe_sha256` in `setup\expected.json`: the `.../lto` entry for the
  default setup, `.../fast` for `--fast`). If it differs, setup says so
  but still installs the game when its start-up check passes; please report
  it with the log.
- If your antivirus quarantines a file, restore it and allow the STILLBLEED
  folder, and please tell us in a bug report so it can be submitted to the
  vendor as a false positive.
- Only download STILLBLEED from its official release page or a launcher that
  links to it.

If setup stops, the reason is in the window, and the full log is
`game\logs\setup.log`. Setup writes it with your Windows user name removed from
paths (as in bug reports), so you can attach it to a bug report; once the game
runs, a report made with **F12** includes it. `STILLBLEED.exe --setup`
opens the setup window again, for example to use another disc image.

To build from source with the developer tools instead, see
[docs/DEVELOPING.md](docs/DEVELOPING.md).

## Settings

### Quick menu

Press **Back** (View) on the controller, or **Esc** on the keyboard, during
play to open the **quick menu** over the paused game: Resume, Quick save,
Quick load (your quick saves with a picture, the time and the area; A on the
row, then A again, loads the latest), Brightness and Volume, Camera / movement
switches, Assists (the same switches as Settings > Assists: A switches one at once,
Right switches it on, Left off, or goes back when it is off; the row reads "Assists · On" while any is on), All
settings, Bug report, Controls, Title screen and Quit game. On the
controller, **X** quick saves and **Y** opens Quick load from anywhere in the menu
(small X and Y buttons beside those rows say so while you use the controller). B or
Esc closes it (an open column first), Back closes it from anywhere, and a
click on the game beside it closes it too; mouse and touch work as well.
Back opens it as soon as you press it (only while the game window is in
front; the controller still plays the game when another window is). If you
press another button while still holding Back, it was a Back+button shortcut
(Steam Input, Windows): the menu closes again at once and the shortcut works
as before. Settings > Controls has an optional **Quick save / load: Back + RB
/ LB** chord (off by default).

### Settings screen

Press **F1**, or **All settings** in the quick menu, to open the **Settings**
screen (over the start screen, **Back** opens it too). **F1**, **Esc**,
**Back** or **B** closes it; opened from the quick menu, B and Esc go back
to the quick menu. Its sections are tabs
across the top: **LB / RB** (or **Shift+Tab / Tab**, or a click) go to the
tab on the left / right; Up / Down on the D-pad or left stick pick an option,
Left / Right change it, and A (or the mouse) selects. **Quit game** is in the
footer (**Y**, or **Q** on the keyboard), and so is **Title screen** (**Start**,
or **T**): it takes you back to the game's title screen with the Dreamcast's
own reset (A+B+X+Y, then Start), pressed for you once Settings has closed. Both
ask first; progress since your last save is lost. Title screen is greyed out
during the opening and on the title screens, and if the game does not reset
(it can ignore the buttons for a moment, e.g. while loading) a message says
"Can't return to the title here". While Settings is open the game is paused
and receives no controller or keyboard input.

At the top you pick a **mode**:

- **Original**: as on the Dreamcast. 4:3, the game's own camera and controls,
  the disc's own loading times, saving only where the game lets you (no quick
  saves), no hints.
- **Enhanced**: borderless fullscreen at your screen's own shape (Auto aspect:
  16:9 on a 16:9 screen, 21:9 or 32:9 on an ultrawide), automatic internal resolution,
  4x MSAA, sharp HUD and text, fast loading, save states (F5 / F9 quick saves
  anywhere), a right-stick camera that stays
  where you put it (L or R3 re-centres), look directions not inverted in third and
  first person, always run when the stick is at full tilt, LB / RB jump between
  the headings of the item list, the triggers zoom the map, subtle spot hints.
- **Custom**: shown as soon as any option differs from both.

The first time you start the game it asks once which of Original or Enhanced
you want, then shows the brightness calibration once. A preset never changes
your brightness (gamma), volume, rumble strength, stick camera and mouse
sensitivity, button mapping or assists.

Sections:

- **Display**: **brightness**: Illbleed is very dark and was made for CRT
  televisions, so "Calibrate brightness" shows the usual test (three dark
  symbols on black: adjust with Left / Right until the middle one is barely
  visible and the right one cannot be seen; A or Enter keeps it, B or Esc
  cancels), and the Gamma slider sets the same value (0.60-1.80; 1.00 =
  the game's picture unchanged). It changes only what your screen shows:
  black and white stay where they are, the dark parts get brighter or
  darker. It works in every mode, Original included; bug-report screenshots
  show the game's own picture, without it. Then fullscreen on/off, borderless or exclusive fullscreen (with
  resolution and refresh rate, which also offers NVIDIA DSR / AMD VSR
  resolutions), VSync, anti-aliasing, aspect ratio (Auto, 4:3, 16:10, 16:9,
  21:9, 32:9; Auto follows your screen, or the window's shape in a window,
  from 4:3 up to 32:9),
  internal resolution (Auto, at most 5x, or 1x-8x), texture filtering, HUD and text (smooth
  as on the Dreamcast, or sharp at high resolutions). After a display change
  Settings asks whether to keep it and reverts it after 15 seconds if you do
  nothing (so a mode your screen cannot show comes back by itself); Keep, or
  simply closing Settings, keeps it. The Display page shows the mode and
  resolution actually on screen, says so if a change was reverted, and warns
  when your display's refresh rate makes motion judder (see
  [Test notes](#test-notes)). Wider
  aspect ratios widen the 3D view; menus, the HUD and the videos keep their
  4:3 shape in the centre.
- **Controls**: right-stick camera, stick camera sensitivity (0.25x-3x: how
  fast the right stick turns and tilts the camera and the first-person free
  look; the mouse has its own sensitivity), re-centre delay, invert
  left/right and up/down for third person and first person, always run on full
  tilt, bumpers jump between item list headings, map zoom, rumble strength,
  button remapping.
- **Audio**: master volume.
- **Gameplay**: spot hints (Off / Subtle: a soft heartbeat in the controller
  near places where the Horror Monitor can still be used, once you have it) and
  their strength; fast loading (disc reads finish almost at once; off = the
  GD-ROM drive's own speed).
- **Saves**: the memory cards (how many are plugged in, what is on each, back
  up, restore and delete; see [Memory cards](#memory-cards)) and quick saves
  (F5 / F9: save and load anywhere). Quick saves are off in Original, where you
  save only where the game lets you, as on the Dreamcast; on in Enhanced. The
  game's own saves work either way. Custom settings from an earlier version
  keep quick saves on. **Open saves folder** shows the folder in File Explorer.
- **Accessibility & Assists**: invincibility, no bleeding, one-hit kills (any
  hit that does damage defeats an enemy; bosses made of several parts need
  each part hit once; hits the game blocks, such as armour or stagger, still
  don't count; damage to you is unchanged), infinite adrenaline, pulse limit, free
  Horror Monitor use, max money (your money stays at $99,999,999, the most the
  game allows, so the shops sell you anything), rumble strength. Assists change
  how the game plays: they are marked "changes gameplay", and Settings shows
  "Assists on" while any is on (nothing is shown over the game). Bug reports
  say which assists are on. Turning an assist off stops it but does not undo
  what it did: health it topped up, enemies it left at 1 HP and the money stay
  (the money also in the game's own save). The Horror Monitor is the
  exception: turning its assist off takes back a monitor the assist gave, and
  keeps one you found yourself (also one found while the assist was on). After
  loading a quick save or a memory-card save, where it came from is not known,
  so it is kept.
- **Help**: updates (**Check for updates**, the daily check; see **Updating** above), the keys, and the bug reporter (see [Reporting bugs](#reporting-bugs)).
- **Developer**: only in developer mode (see [Controls and hotkeys](#controls-and-hotkeys)).

Settings are saved in `illbleed.ini` next to `illbleed.exe` when the menu
closes. The full list of options is in
[docs/DEVELOPING.md](docs/DEVELOPING.md#settings-screen-and-developer-menu-full-reference).

## Controls and hotkeys

### Controller (default mapping)

| Xbox controller | Dreamcast |
|---|---|
| A / B / X / Y | A / B / X / Y (in the game: A examines / takes / talks, B cancels, X jumps, Y opens the map and attacks in a fight, R looks in first person and uses a ranged weapon) |
| LB / RB and LT / RT | L / R triggers |
| LB / RB in VISITOR STATUS > ITEM LIST | previous / next heading: RECOVERY, THE OTHERS, DOCUMENTS (Enhanced; Settings > Controls > Menus) |
| LT / LB and RT / RB on the map | zoom out / in, 0.25x to 4x; both together: back to the game's scale (Enhanced; Settings > Controls > Menus) |
| Start | Start |
| D-pad, left stick | D-pad, analog stick |
| Left stick in the bonus minigame (after a clear) | also the D-pad, 8 directions (the minigame reads only the D-pad; Enhanced; Settings > Controls > Movement) |
| Right stick | camera (when the right-stick camera is on) |
| Right stick clicked in (R3) | re-centre the camera, as L does |
| Back (View), pressed on its own | open / close the quick menu (over the start screen: Settings) |
| X / Y, in the quick menu | quick save / open Quick load |
| Back + RB / Back + LB | quick save / quick load, with that option on (Settings > Controls; off by default) |
| Hold A+B+X+Y, then press Start | soft reset: back to the title screen (the Dreamcast's own reset). During the opening movies, the title logo and PRESS START BUTTON it closes STILLBLEED instead, as the Dreamcast went back to its own menu there; Settings > Title screen does the reset for you and only where it goes to the title |

Buttons can be remapped under Settings > Controls. In the game, R switches to
the first-person view and L re-centres the camera. R3 re-centres it too: click
the right stick in and let go (holding it in and pushing the stick up or down
moves the right-stick camera nearer or farther instead). In the first-person
view with free look on, R3 turns the look back to where the view opened. If
you map R3 to a Dreamcast button, it is that button instead.

### Keyboard and mouse

In fullscreen (borderless or exclusive) the mouse is captured as soon as you
play with the keyboard (a key bound to the game) or move the mouse over the
game; in a window, click in the game window to capture it. Captured, the
cursor is hidden and kept in the window, and the mouse turns the camera (the
right-stick camera in third person, the free look in first person; Settings >
Controls has the options, mouse sensitivity and invert). On the game's pause
screens (VISITOR STATUS, map) it stays captured but does not turn the view (on
the map it scrolls the map). The mouse is let go when Settings or the developer
menu opens (captured again when it closes), when you switch to another window,
and on Esc in a window; in fullscreen the next key or mouse movement captures
it again (never on a pause screen), in a window click again. The click that
brings the game back to the front is not passed to the game. Pad and keyboard
work together; playing with the pad alone never captures the mouse (the
pointer is just hidden).

| Key / button | Action (Dreamcast button) |
|---|---|
| W A S D | move (full tilt: runs with "Always run on full tilt"); in the bonus minigame also the D-pad (with its stick option on) |
| Left Shift (hold) | walk |
| Left mouse button | action or attack: examine / take / talk (A) while exploring, attack (Y) in a fight |
| F | attack (Y); works only in a fight |
| Space | jump (X) |
| E, Enter | examine / take / confirm; in the Horror Monitor lens: search (A) |
| Q, Backspace | cancel / back (B) |
| Right mouse button, V | first-person view, R (then E opens the Horror Monitor); in a fight, a ranged weapon if you carry one |
| R, middle mouse button | re-centre the camera (L); in the first-person free look, the look |
| R / V in the item list | previous / next heading (L / R, with the item list heading jump on) |
| Tab, M | map (Y; in a fight this button attacks) |
| Mouse wheel on the map | zoom in / out (with the map zoom on) |
| Move the mouse on the map | scroll the map (as the stick does, following the mouse; mouse sensitivity sets the speed) |
| Right mouse button on the map or VISITOR STATUS | back: closes the map, leaves VISITOR STATUS or its page (B); the other mouse buttons do nothing there |
| P | Start: VISITOR STATUS (items, character, map); the title screen's PRESS START BUTTON also takes Enter and the left mouse button |
| Arrow keys | D-pad: camera mode in third person, menus |

Every one of these can be rebound under Settings > Controls > Keyboard and
mouse (click a slot, press the key; right-click clears it; Default keys
restores these). In the ini: `key_<action> = Q, Backspace`. The left mouse
button's "action or attack" (`key_context`) decides when you press it: in a
fight (an enemy has come for you, until it is beaten) it attacks, otherwise it
is the action button. On PRESS START BUTTON, the keys bound to action and the
left mouse button's binding (Enter, E and the left mouse button by default)
press Start, and only Start: rebound, the rule follows those two bindings.
Everywhere else they are unchanged.

Up to 1.1.1 the "Jump / attack" key only jumped, and nothing on the keyboard
or the left mouse button attacked. An illbleed.ini from before this is moved
once: its `key_attack` line becomes `key_jump`, and attack gets F (or the
first free key of G, C, X). Keys you changed yourself are kept.

| Key | Action |
|---|---|
| **F1** | Settings screen |
| **Esc** | open / close the quick menu (it no longer acts as Start; P does); close the Settings screen; in a window, let the mouse go |
| **F5** | quick save (a save state of the whole game); with quick saves on (Settings > Saves; on in Enhanced, off in Original) |
| **F9** | quick load; with quick saves on |
| **Shift+F9** | load an older quick save: each F5 keeps the previous five quick saves as backups; press Shift+F9 again to go further back; with quick saves on |
| **F12** | bug report (see [Reporting bugs](#reporting-bugs)) |
| **Alt+Enter** | switch between window and fullscreen |
| **Shift+F1** | developer menu, only in developer mode (see below) |

**Developer mode** adds the developer tools (performance readout, renderer and
audio internals, save-state slots, game state) as a **Developer** tab in
Settings and on **Shift+F1**. It is off by default. Turn it on in
**Settings > Help**: choose **Show advanced options**, then switch on
**Developer mode** (the same switch turns it off; the choice is saved). It can
also be set with `developer_menu = 1` in `illbleed.ini` or by starting the game
with `--dev`.

A quick save or load that worked shows the game's own memory card save icon
for a moment above the Horror Monitor: with an orange frame when saved, a
purple frame when loaded. **Quick save / load indicator** (Settings > Saves)
shows a short message there instead, or nothing; a save or load that fails
always says so in text. The icon is read from your copy of the game each time
it starts (as setup reads it for the desktop icon); if it cannot be found, the
message shows.

With quick saves off, F5, F9 and Shift+F9 only show "Quick saves are off
(Settings > Saves)"; the developer save slots do the same. A bug report (F12)
still includes its save state.

Quick saves are separate from the game's own saves. The game saves to a virtual
memory card, `saves\vmu_a1.bin` next to `illbleed.exe`; quick saves go to the
same `saves` folder (`quicksave.ilbstate`, with backups `quicksave.1.ilbstate` to `quicksave.5.ilbstate`).
Quick saves made with an older build load in newer builds when the game code
they need has not changed; otherwise the load is refused with a message and
the game carries on. A short message confirms each one ("Quick saved" with the
time, "Quick save loaded"); if a quick save cannot be written (a full disk, a
file held by another program), a message says so.

### Memory cards

Illbleed's save and load screens let you pick a memory card: Left / Right
choose the controller port (A to D), Up / Down the slot. Each card holds one
Illbleed save file (7 blocks) with three saves. **Settings > Saves > Memory
cards** plugs in 1, 2 or 4 cards: card A1 (`saves\vmu_a1.bin`), then B1, C1
and D1 (`vmu_b1.bin` and so on, each in the first slot of its port's
controller; A2 is the Jump Pack). A new card's file is made, blank, the first
time the game sees it. The count applies at the next start, and changing it
never changes what is on a card: a card you unplug keeps its file and comes
back when you plug it in again.

The same page lists each card's files with their size and date, what is in
Illbleed's saves (who, where, money) and the free blocks, and for each card:

- **Back up card A1**: copies the card to
  `saves\backups\A1-<date>-<time>.bin` (a plain card image that Dreamcast
  emulators read too). Refused while the game is saving to the card.
- **Restore card A1 from a backup**: pick a backup and confirm.
- Choose a file to **delete** it from the card (you are asked first).

A restore or a deletion is done the next time STILLBLEED starts, before the
game reads the card: the game keeps the card's index in memory while it runs,
so changing the card under it could lose saves. Until then the page shows
what will happen, with **Cancel the change**. When it is done, the card as it
was is kept in `saves\backups` (`...-before-restore.bin`,
`...-before-delete.bin`), the new card is checked, and a message says what
happened; if anything is wrong the card is left as it was.

**Load only save states you trust.** A save state (F5 / F9 quick saves, the
developer save slots, the `.ilbstate` file a bug report can include) is a
snapshot of the whole emulated machine. STILLBLEED checks a state's structure
before loading it and refuses damaged or implausible files, but a state can
still put the game into any situation the console itself could be in. Load only
states you made yourself or got from someone you trust, not states downloaded
from unknown sources. The game's own saves (`saves\vmu_a1.bin`) are ordinary
memory-card data.

### Where the files are (portable)

Everything the game writes lives in the folder that holds `illbleed.exe`
(`game\` in the install folder); the game writes nothing to the registry,
AppData or the Documents folder, so the folder can be moved or copied whole
(for example to a USB drive). Only setup writes outside it: the build cache
in `%LOCALAPPDATA%\STILLBLEED`, and, for an install into another folder, the
Start menu / desktop shortcuts and the Installed apps entry (under
`HKEY_CURRENT_USER`). A moved install still runs; its shortcuts and its
Installed apps entry then point to the old place (start the release's
`STILLBLEED.exe` and install into the new folder to make new ones).

| Path (next to `illbleed.exe`) | What |
|---|---|
| `data\files\1ST_READ.BIN` | the game, used when `illbleed.exe` is started with no arguments |
| `data\illbleed.sbd` | the installed game data (a sector-exact copy of your disc, with checksums; `disc_image.txt` then names it); without it, the disc image is read in place (next row) |
| `data\disc_image.txt` or `data\*.gdi` / `*.chd` / `*.cue` | the disc to read, the game data or an image in place: the path on the first line of `disc_image.txt` (UTF-8; absolute, or relative to `data`), else the only `.gdi`, `.chd` or `.cue` in `data`; with several, the first (`.gdi`, then `.chd`, then `.cue`, each by name) whose IP.BIN is the USA disc (T46001N V1.002), none: no disc and the list in the log |
| `illbleed.ini` | settings |
| `saves\vmu_a1.bin` | the game's own saves (the virtual memory card A1; `vmu_b1.bin`, `vmu_c1.bin`, `vmu_d1.bin` for more cards) |
| `saves\backups\` | memory card backups (Settings > Saves); `saves\pending\` holds a restore or deletion until the next start |
| `saves\quicksave*.ilbstate` | quick saves |
| `saves\log.txt` | the log of this session; the one before is kept as `saves\log.prev.txt` |
| `illbleed_pipelines.bin` | the Vulkan shader cache (rebuilt when missing; in `%LOCALAPPDATA%` only if this folder is read-only) |

The log is always written, however the game is started (from a launcher, a
shortcut or a console): `saves\log.txt`, and the console or launcher still
shows the same lines. `ILLBLEED_LOG=<file>` writes it elsewhere and
`ILLBLEED_LOG=0` turns it off. When the error output is redirected to a file
(`illbleed.exe 2> out.txt`, or a launcher that captures it), that file gets the
same lines as `saves\log.txt`; redirected to the log file itself
(`tools/play.ps1`), that file is the log.
Developers can still pass paths: `illbleed.exe <1ST_READ.BIN> [disc.gdi]`, or
set `ILLBLEED_GDI`, `ILLBLEED_INI`, `ILLBLEED_VMU` and `ILLBLEED_SAVESTATE_DIR`
(the log and the quick saves follow `ILLBLEED_SAVESTATE_DIR`, else the folder of
`ILLBLEED_VMU`).

## Test notes

- **Played through to the end, but by one player on one PC.** Every attraction,
  all three final-painting bosses, the endings including the true ending, New
  Game+ and the secret minigame have been played on the 1.0 release candidates; the
  scripted release check covers the park, the graveyard tutorial, the first
  attraction, bosses and the true ending's final fight. Something only another
  PC, controller or play style meets may still turn up: please report it (F12).
- **One-hit kills** has been checked on the regular enemies of the second to
  fourth attractions (including the third's puppet and the fourth's doll), on the
  Queen Worm (the second attraction's boss) and on the sixth attraction's boss
  (eight rings, each needing its own hit). An enemy type not yet checked may
  behave differently: please report it.
- **One volume only:** music and sound effects share one mix (no separate
  volumes yet).
- **The software renderer is experimental** (used only without a Vulkan 1.3
  GPU): the game runs at a third to two thirds of full speed, and while the
  Settings screen is open it drops to a few frames per second, because the
  processor draws the menu at full screen resolution. Settings still works,
  just slowly. It is not supported; a Vulkan 1.3 GPU is the requirement.
- **Refresh rates:** the game runs at 60 fps (59.94). On a display whose
  refresh rate is not a multiple of 60 Hz (for example a 75, 144 or 165 Hz
  desktop, in a window or borderless fullscreen) motion can judder: moving
  edges, such as hair, may look doubled or trailing. For the smoothest motion
  use exclusive fullscreen at 60 Hz, set your display to 60 Hz, or enable
  G-Sync/FreeSync (with VSync on). Settings > Display shows this hint when it
  applies. At 60 Hz and 120 Hz the game runs in step with the screen (about
  0.1% faster or slower than the console), so no frame is shown twice.
- **Exclusive fullscreen and DSR resolutions** have been tested less than
  borderless fullscreen.
- **Widescreen edges in a few 4:3 scenes:** a scene the game draws for 4:3
  may briefly show the background, such as the sky, at the sides in
  widescreen. The trapdoor trap by the mud outside the house no longer does,
  and no other such scene is known. The 4:3 aspect (Settings > Display)
  shows them as on the console.
- **Loud scenes** clip as they do on the console (the game's mix goes over full
  scale). The developer menu has an optional limiter.
- **Controllers:** only XInput controllers are read directly; the first one
  connected is player 1.
- **Only the USA disc** (T-46001N, V1.002) is supported.

## Reporting bugs

Bugs go to the project's issue tracker:
https://github.com/Recompost/STILLBLEED/issues (questions to its
Discussions; security issues privately, see `.github/SECURITY.md`).
The game has a bug reporter that collects everything needed for you:

1. When something goes wrong, press **F12** right away (or open Settings with
   **F1** and use **Help > Create bug report**). The game keeps running; after a
   moment a message shows where the report went.
2. The report is a folder, `STILLBLEED-report-<date>-<time>`, plus a zip of it
   next to it, in the `bugreports` folder (with `tools/play.ps1`:
   `build\play\bugreports`; otherwise next to `illbleed.exe`). It holds a
   screenshot, the log, your system (Windows version, CPU, RAM, GPU and driver,
   displays, controllers), your settings, the controller, keyboard and mouse
   input the game received in the last minutes (at most 10; nothing typed in
   other programs), the last 2 seconds of pictures (Settings > Help turns them
   off), a frame-time and audio summary, and `report.txt` with three questions: what
   happened, what you expected, and whether it happens again.
3. In Settings > Help, **Open a bug report on GitHub** opens the issue form in
   your browser, already filled in with your version and system. Answer the
   questions there and attach the zip.

**Save states are private.** The report folder always has a save state of the
moment (`savestate.ilbstate`), but it holds the game's memory, so the zip
leaves it out unless you tick **Include a save state** in Settings > Help (or
set `bugreport_savestate = 1` in `illbleed.ini`). If you include it, send the
zip privately; never attach it to a public issue.

**Privacy:** the game sends nothing anywhere: you decide what to send. Your
Windows user name is removed from every path in the report (your profile
folder shows as `%USERPROFILE%`, your user name as a folder elsewhere as
`%USERNAME%`), and the report contains no computer name or device serials.
Send the report's zip rather than files picked from the game folder: the
session log in `saves\log.txt` itself is not redacted (the copy in the report
is).

The report includes the session log (`saves\log.txt`, or `build\play\log.txt`
with `tools/play.ps1`), whichever way the game was started, unless it was turned
off with `ILLBLEED_LOG=0`.

## Credits

- **STILLBLEED:** Recompost (machine-crafted, human-tuned recomps).
- ***Illbleed*:** developed by Crazy Games and published by SEGA (2001). All
  rights to the game belong to its owners.
- **DCRecomp's [IllbleedRecomp](https://github.com/DCRecomp/IllbleedRecomp) and
  [BlueStingerRecomp](https://github.com/DCRecomp/BlueStingerRecomp)** (MIT):
  parts of the sound emulation (ARM7, AICA), the PowerVR2 renderer, the Vulkan
  backend and the per-pixel translucency sorting were ported from their C++
  code to C, and the shadow volumes follow BlueStingerRecomp's model. STILLBLEED
  is a separate project that went a different way: it chose the C route. Its
  translated game code is plain C rather than C++, from its own SH-4
  translator, built by a small
  bundled compiler. Its timing is calibrated on real Dreamcast hardware, and
  the ported parts have since been extended and corrected. Many thanks to the
  DCRecomp team for making their work open.
- **Dear ImGui** by Omar Cornut (MIT), with Sean Barrett's stb libraries and
  Tristan Grimmer's ProggyClean font: the Settings screen.
- **Stefanos Kornilios Mitsis Poiitidis** (sh4_fpu_approx, MIT): the bit-exact
  SH-4 FPU model; **GeneralAtrox** (sh4-fsca-rom): the FSCA table hashes.
- **The Khronos Group:** Vulkan headers.
- **libchdr** by Romain Tisserand (BSD-3-Clause), with the LZMA SDK, miniz,
  Zstandard and dr_flac decoders: reading `.chd` disc images.
- **llvm-mingw** by Martin Storsjö (LLVM, mingw-w64) and **CPython**: the
  compiler and the Python that setup uses to build the game on your PC.
- **reshaped/sonic-adventure-2** decompilation: the Katana SDK function names
  were matched through it.
- **KallistiOS**, **MAME**, **Neill Corlett** and **Flycast**: hardware
  documentation and behaviour references (Flycast as the comparison oracle; no
  code copied).

Full licences and attributions: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## For developers

How the recompilation works, how to build from source, the test tools and every
environment variable are in **[docs/DEVELOPING.md](docs/DEVELOPING.md)**.
The rules for contributions (no game data, no GPL code, the tests that must
pass) are in [CONTRIBUTING.md](.github/CONTRIBUTING.md); security issues are
reported privately as described in [SECURITY.md](.github/SECURITY.md).

## Licence

STILLBLEED's own code is under the MIT licence: see [LICENSE](LICENSE).
Third-party code keeps its own licence: see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The licence covers this
project's code only, not *Illbleed* or anything built from your disc.
