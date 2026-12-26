# Changelog

STILLBLEED's releases, newest first. Version numbers are the git tags; each
date is the date of the tagged commit.

This file was started during v0.7.8. The entries for earlier versions, and
the fuller detail of the entries up to v0.7.13, are reconstructed from the
git history (commit messages and diffs).

## v1.2.1 (2026-12-26)
### Fixed
- **Memory card saves are kept after a quick load:** if you made a quick save while the page with the three save slots was open, saved to a slot and then loaded that quick save, saving to another slot emptied the first one. The game now reads the memory card again after every quick load.
- **A quick save waits for the memory card:** made while the game is saving to the memory card, it is taken as soon as that save is finished.

## v1.2.0 (2026-12-26)
### New
- **Synced to your display:** the game now runs in step with the screen when its refresh rate is close to a multiple of 60 Hz, so motion is more even. The speed changes by about 0.1% and the sound is matched to it.
- **The quick menu's list goes round:** Up on Resume goes to Quit game and Down on Quit game goes to Resume, with the controller (D-pad or left stick) and the keyboard. A held direction still stops at the first or last row, so the list never spins. The Camera / movement column goes round the same way.
- **Enhanced keeps the right-stick camera where you leave it:** after you let go of the stick the view stays at the angle you chose, until a menu, a cutscene, an event camera or a new area resets it (as the "hold" setting always did). An illbleed.ini saved as Enhanced moves to this; Original still eases the camera back, and a Custom setting is kept exactly as you saved it.
- **"Update to v…" in the quick menu,** just above Quit game, when a check you ran (or the daily check you turned on) found a newer version. Press it twice to download and install it. Installs made with a launcher are updated by the launcher as before.
- **Auto resolution is lighter on very large screens:** on a 5K or 8K display, or a large virtual display (streaming, remote desktop), Auto now renders at most 5x (2400 lines) and scales the picture up, instead of 6x-8x. 4K and smaller screens look as before; a resolution chosen in Settings is kept.
- **Bug reports can keep the last 2 seconds of pictures** (Settings > Help, on by default), so a one-frame flash is still in the report. The report also says how evenly pictures reached the screen.
- **Bug reports can be played back:** a report also holds the controller, keyboard and mouse input the game received in the last minutes before it (at most 10), so a problem can be looked at the way it happened. Keys pressed in other programs are never recorded.

### Fixes
- **You can attack with the keyboard and mouse.** In a fight the left mouse button attacks, and so does the new Attack key, F. Before, both the left button and Space only jumped there. Space is now called Jump; the right mouse button is R as before (a ranged weapon, if you carry one). All of them can be changed in Settings > Controls > Keyboard and mouse. Your settings file is updated once and keeps the keys you changed.
- **Changing a key works when another key is stuck down** or held by another program; the slot used to stay at "press a key...".
- **Less delay between the controller and the screen in some starts:** pictures could queue up in front of the display and stay there for the whole session. The queue is now noticed and emptied.
- **Fewer short hitches:** textures that are no longer needed are freed a few at a time instead of half of them at once.
- **Starting the game twice opens it once.** A second start with the same settings now brings the running game to the front. Before, two copies ran at the same time, and a double start could also switch the game to the software renderer.
- **The game no longer stays in memory after its window has closed,** which happened rarely.
- **No more sky flashing at the sides of the trapdoor scene** by the mud outside the house in widescreen: the sides stay black, as the scene is drawn.
- **The fire trap behind a door fills the whole picture in widescreen.** The walls beside the door used to vanish when the fire came, which left black bars with only the glow on them.
- **Quick saves, memory cards, settings and the shader cache from 1.1.1 carry over:** 1.1.1's quick saves load and play on exactly as before.

### Building
- **Neutral names in the runtime:** switches and build settings are `DCRT_X` now; every `ILLBLEED_X` and `STILLBLEED_X` name still works (`DCRT_X` wins if both are set). The installer's names come from `config/package.json`. Nothing a player has is renamed: `illbleed.ini`, saves, quick saves, the shader cache and the install stay as they are.
- **STILLBLEED builds on dc-runtime, the shared runtime, which the source has in its own folder, `dc-runtime/`; the rest is only Illbleed's own code.** The translator, the runtime, `third_party/`, the installer and the shared tools moved out; CMake includes dc-runtime's package (`-DDC_RUNTIME_DIR=<checkout>`, docs/DEVELOPING.md "The runtime"). Illbleed's modules stay in `runtime/src` with the current code: the descriptor and its registration (`game_illbleed.c`, `games.c`), the assists (`cheats.c`), the free camera, the spot hints, the map zoom, the item-list jumps, the minigame's stick, widescreen (`ill_wide.c`), its Settings rows (`overlay_illbleed.cpp`), the first-person invert and the keyboard's fight test (`ill_pad.c`), the menu sounds' loader and the status log. The runtime reaches them only through the descriptor: new hooks for the camera's reset and re-centre, the status log, input scripts' walk-to, the title state for Settings' Title screen (Illbleed's modes 2, 3, 4 and 7 are the runtime's 2; the log then says mode 2 where it said 3, 4 or 7) and the menu sounds; the developer menu's Stats page and Camera rows are Illbleed's own rows. Their tests came along (test_cheats, test_gdfs, test_mapzoom, test_menujump, test_minigame, test_ui_sound_game, and test_illbleed for the registration, every flag and hook, the fight test and the title modes).

## v1.1.1 (2026-12-15)
### New
- **Controller shortcuts in the quick menu: X quick saves and Y opens Quick load,** from anywhere in the menu. Small X and Y buttons beside those rows show it while you use the controller.
- **Assists in the quick menu:** switch them on or off without opening Settings (the same switches as Settings > Assists, saved the same way). A switches one; Right switches it on and Left off, and Left on one that is off goes back. The row reads "Assists · On" while any is on.

### Fixes
- **The quick menu's Volume and Brightness sliders no longer freeze the game** when clicked or dragged while the setting is not a multiple of 5 (for example a volume of 33 typed into the settings file).
- **Shift+F1 over the quick menu no longer leaves the controls dead.** With developer mode off it now just says how to turn it on and the quick menu stays open.
- **Quit game and Title screen in the quick menu work with the controller and keyboard.** Choosing them with A, Enter or Space cancelled the question at once (a mouse click worked).
- **Esc frees the mouse again in a window.** Since 1.1.0 Esc opened the quick menu but the mouse was captured again when it closed; now it stays free until you click in the game.
- **Quick-save pictures show the right moment** with the Vulkan renderer. A quick save could get an older picture (or none) when the game was mid-frame.
- **A quick save that could not be written keeps the previous one's picture.** When another program held the file, the previous quick save was put back but lost its picture and area in the Quick load list.
- **The quick menu's Quick save row no longer stays on "Saving…"** when a save fails; the message says why.
- **Vulkan copes better when the graphics card runs short of memory:** busy scenes at high resolutions no longer stutter and keep their see-through effects where they fitted before, textures are no longer garbled after a rare failed frame, and a lower MSAA level works after a higher one ran out of memory (picking the setting again tries again).
- **Crash reports are more reliable:** the log's last lines are saved before anything else, also when the game runs out of stack, and the crash file is now written by a separate process that gets at most 10 seconds, so writing it can no longer freeze the game.
- **The first-start and start-screen texts say where Settings is now:** F1, or the quick menu (Back on the controller, Esc). They still said Back opens Settings.
- **The Back + RB / LB quick save / load shortcut is easier to press:** it now works with the two buttons pressed in either order or together, and while other buttons are held, which keep working in the game. Each press does one quick save or load.
- **A quick save pressed just after a quick load no longer replaces that load** (it moved the save you were loading to the backups); the quick save is skipped.
- **The Quick load list no longer misses a quick save made just as it was being read.**
- **F1 closes Settings for good** when it was opened from the quick menu and the assists notice comes up first; answering the notice went back to the quick menu.

## v1.1.0 (2026-12-14)
The handheld update: a quick menu on Back (and Esc) with quick save, quick load with pictures, brightness, volume and the camera switches; Illbleed's own menu sounds; menus readable and tappable on handheld screens; a lighter Auto resolution on integrated GPUs; fewer hitches with Vulkan; and settings that are no longer lost when the game is closed unusually.

### New
- **Quick menu.** Press Back on the controller (Esc on the keyboard) to pause and open a menu at the side of the screen. It has:
  - Resume, then Quick save and Quick load;
  - Brightness and Volume;
  - the camera and movement switches;
  - All settings, Bug report and Controls;
  - Title screen and Quit.
  F1 still opens the full Settings. Mouse and touch work too.
- **Quick load with pictures.** Each quick save now keeps a small picture of where you were, the area and how long ago. In the quick menu, A on Quick load loads the latest (press A again to confirm); Right shows the older ones to pick from.
- **Menu sounds,** using Illbleed's own sounds, read from your disc. They play only in menus, never during play. On in Enhanced, off in Original; switch them in Settings > Audio > Menu sounds.
- **Optional controller shortcuts:** Back + RB quick saves, Back + LB quick loads. Off by default; Settings > Controls.
- **Keyboard:** Esc now opens the quick menu; P is Start.

### Fixes
- **Settings are no longer lost** when the game is closed unusually (the console window closed, a crash, Windows shutting down). They're saved a second after each change. A failed save is reported on screen.
- **Fewer hitches with Vulkan:**
  - when entering new areas;
  - the first time anti-aliasing is needed in a scene;
  - in busy scenes with many see-through layers at high resolutions.
- **Smoother on handhelds and laptops without a graphics card.** With Internal resolution on Auto, integrated graphics now get a slightly lower resolution: 2x instead of 3x on a 1080p screen. PCs with a graphics card are unchanged.
- **Menus on handheld screens:** the smallest text is larger on screens under about 880 pixels high, and taps work as clicks.
- **The software renderer no longer freezes** on rare far-off shapes.
- **The mouse pointer stays hidden** after F5, F9 or F12 while you play with a controller.
- **`saves\log.txt` is always written,** including when a launcher captures the game's output.
- **Better crash reports:** a crash now records where it happened in `saves\log.txt` and a crash file beside it, so bug reports can pin it down.
- README: fixed stray `**` showing on RecompLauncher's page.
## v1.0.2 (2026-12-13)
### Fixes
- **No console window beside the game when a launcher starts it.** RecompLauncher (and double-clicking game\illbleed.exe) started the game with a console window of its own, and closing that window ended the game. The game now closes a console that was made for it alone; from a terminal the console is shared and stays, and output a launcher captures (a pipe or file) is untouched. STILLBLEED.exe and the shortcuts already started the game without one.

## v1.0.1 (2026-12-13)
### Fixes
- **Setup failed for most players** ("the built game does not behave like the reference build"; RecompLauncher reports 202292 and 202762, both with a byte-identical game). The game's virtual memory card used the PC's local time while the console's own clock uses UTC; a fresh card's date therefore depended on the time zone, the game reads it while booting, and setup's start-up check only passed in the time zone its reference was recorded in. The memory card now uses UTC like the console clock, so the game behaves the same everywhere. Proven: the fixed game in any time zone matches 1.0.0 run in UTC at every checkpoint (all hardware areas, every 10 vblanks); only guest RAM's card date differs from 1.0.0's reference, which is re-recorded.
### Tests
- test_maple: a fresh card's date is checked byte for byte in four time zones (east, west, half-hour, UTC); it fails on 1.0.0's code.
- golden_tz_*: the whole-game golden route also runs in three foreign time zones.
## v1.0.0 (2026-12-11)
### Player-facing
- **Settings > Title screen** (in the footer beside Quit game: **Start** on the controller, **T** on the keyboard, or a click): back to the game's title screen. It asks first ("Return to the title screen?"; progress since your last save is lost), then closes Settings and does the Dreamcast's own reset for you (A+B+X+Y, then Start), so the game goes back to PRESS START BUTTON exactly as on the console. It works in the park and the attractions, on the pause and map screens, in the intro story, on the memory card and OPTIONS screens and in the bonus minigame. It is greyed out during the opening and on the title screens, where the Dreamcast's reset closes the game instead (the console went back to its own menu there); if the game does not take the reset (it can ignore the buttons for a moment, e.g. while loading), a message says "Can't return to the title here".
- **PRESS START BUTTON** now also takes **Enter** and the **left mouse button** (before, only Start: Esc or P on the keyboard). That press counts as Start only, so it never also picks NEW GAME on the menu that follows. Everywhere else Enter and the mouse do what they did (in play Enter still examines). If you rebound the keys, the keys bound to "Action / examine / confirm" and to the left mouse button's "Action or attack" binding do this.
- README and Settings > Help: the Dreamcast's own reset (A+B+X+Y, then Start) during the opening movies or on PRESS START BUTTON closes STILLBLEED, as the Dreamcast went back to its menu there.
- Turning the Free Horror Monitor use assist off now takes back the monitor it gave you (owner's report: Eriko kept the monitor after the assist was switched off). A monitor you found yourself is kept, also one you picked up while the assist was on, and so is a monitor in a loaded quick save or memory-card save, where it is not known who gave it. Before, switching the assist off left its monitor in place until the game itself cleared the inventory (entering an attraction, a soft reset or a game over).
- **Setup installs STILLBLEED like other Windows programs.** Its window is now one flow: the disclaimer first (once, before the first install; tick "I have read this, and I own a copy of Illbleed for the Dreamcast" to go on), then the disc image and an **Install folder** (default `%LOCALAPPDATA%\Programs\STILLBLEED`, no administrator rights; **Change...** picks another; Program Files and the Windows folder are refused, since the game keeps its saves and settings in its own folder), Start menu (ticked) and desktop (unticked) shortcuts, progress, and a last page with **Launch STILLBLEED** (ticked) that says the downloaded folder can now be deleted. Choosing the folder you unpacked keeps STILLBLEED there (portable), as before.
- **Uninstall from Settings > Apps > Installed apps** (an install in another folder is listed there, publisher Recompost; also `STILLBLEED.exe --uninstall`). It removes the game, its shortcuts and the entry, and asks first whether to delete your saves and settings: by default they are kept in the install folder's `game\` (and it says where), so installing there again picks them up. It also offers to delete the build cache. Only STILLBLEED's own files are installed and removed: a disc image, notes or another program's folder that you keep in the same folder (also in the unzipped folder, when you install there) is never copied, moved or deleted. If a file cannot be removed (still open in another program), the uninstall keeps `STILLBLEED.exe`, the shortcuts and the Installed apps entry, so you can close the program and uninstall again. A folder that only has a `STILLBLEED.exe` in it is not uninstalled, and a RecompLauncher install is neither uninstalled nor used as an install folder here (the launcher manages it).
- Starting a newer release's `STILLBLEED.exe` while STILLBLEED is installed offers **Update the installed copy** (the default): the new release is copied there and the game rebuilt from your installed game data, keeping saves and settings, the same way as the in-game updater (which also keeps the Installed apps version up to date). **Install a separate copy** is the other choice. Once the installed copy's files are being replaced, Cancel and the close button wait for it to finish (if anything fails it rolls back to the previous version). An install that was cancelled or failed while copying can be installed into again.
- The setup window and the update window follow Windows' light or dark mode (dark title bar and controls in dark mode) and stay sharp at any display scaling, also when moved to a monitor with another scaling.
- **Portable install** in the setup window (unticked by default): no shortcuts and no Installed apps entry; ticking it sets the install folder to the one you unpacked (**Change...** can still pick another, which gets a copy as usual). Saves and settings stay in the folder as always; the finish page says to remove it by deleting the folder (copy `game\saves` and `game\illbleed.ini` first to keep your saves). Without a window: `STILLBLEED.exe --headless --install-dir <dir> --portable`.
- The game no longer opens a console window when setup or the updater starts it (its log is still `game\saves\log.txt`).
- The **Fast setup** check box is gone from the setup window; `STILLBLEED.exe --setup --fast` still builds without link-time optimisation.
- RecompLauncher / Quiver installs are unchanged: in the launcher's folder, no install folder page, no shortcuts, no Installed apps entry, no second disclaimer.

### Under the hood
- `STILLBLEED.exe` (tools/setup/stub.c) has new headless options: `--headless --install-dir <dir> [--shortcuts start,desktop|none] [--no-register]` and `--uninstall [--root <dir>] --headless [--delete-saves] [--keep-cache]`. `--headless` without `--install-dir` installs in place as before, so the gate's install step is unchanged. `--ui-shot <dir> [--ui-dpi N] [--ui-theme light|dark]` saves every page of the window as PNGs for review. New: tools/setup/install.c (folder checks, package copy, the `.stillbleed-install` manifest of the files the install owns, the Installed apps entry, shortcuts, uninstall file selection) and tools/setup/theme.c (light/dark, owner-drawn controls, PNG capture), with tests test_setup_install (pure logic and file removal) and test_install_flow (install elsewhere, refusals, update, uninstall keep and delete, on a test registry key and shortcut folder). The package lists its own top-level names in `setup\package-files.txt` (written by tools/make_release.py); the copy, the manifest, the updater's swap and the uninstall use only those names (and a built-in list when the file is missing), and the manifest is written before the copy starts.
- The game window's class name is now `STILLBLEEDWindow` (was `IllbleedRecompWindow`).

## v0.7.32 (2026-12-11)
### Player-facing
- The mouse pointer now also hides during play when you use the controller (in v0.7.31 it hid only while Settings or the start screen was open: the check ran only on paused frames). It comes back as soon as the mouse moves or a key is pressed.
- New default keyboard layout: Space is the X button, which jumps while exploring and attacks in a fight (as on most PC games); E and Enter examine / take / confirm (A); F is no longer bound (it was X, so it jumped while exploring). The left mouse button is unchanged (examine while exploring, attack in a fight). Settings > Controls > Keyboard and mouse calls X "Jump / attack". An illbleed.ini that still has the old default keys is moved to the new layout once, with a short message ("Space now jumps (and attacks in a fight); E examines"); keys you rebound yourself are kept, and nothing is ever left without a key: if you changed only the action keys, Space is added to attack (F stays) when no other action has it; if you changed only the attack keys, nothing moves.
- In fullscreen (borderless or exclusive) the mouse is now captured as soon as you play with the keyboard or move the mouse over the game; no click is needed. It is never captured while Settings, the start screen or the first-launch question is up, or from the game's pause screens, and after switching windows the next key or mouse movement captures it again (the click that brings the game back is still not passed to it). In a window, a click captures the mouse as before; playing with the controller alone never captures it.
- Very high picture settings (internal resolution 4x with SSAA 2x, a 6826x3840 picture) no longer hitch in scenes with a lot of translucency: the memory for see-through surfaces is now sized for the picture instead of a fixed 512 MiB, so it no longer runs out, grows in small steps and draws several frames again (40-60 ms hitches and an audio underrun each time, in the owner's play-test of v0.7.31). The first frame at such a setting takes a little longer once. Default settings are unchanged.

## v0.7.31 (2026-12-11)

### Player-facing
- PCs without a working Vulkan get a proper fallback: the software renderer (640x480, at the aspect ratio you chose) shown through Direct3D 11 (the graphics card, or Windows' WARP software device), with GDI only as the last resort; a message says so at start, and Settings > Display > advanced options has a new **Renderer** row (Auto / Vulkan / Software) that shows what is in use and why. If the game closes while Vulkan is starting (a driver crash or hang), the next start uses the software renderer by itself and says how to try Vulkan again ("Try Vulkan again" in the same place). Nothing changes on PCs where Vulkan works.
- Widescreen works with the software renderer too: every aspect ratio in Settings (16:9, 16:10, 21:9, 32:9, Auto) shows the same picture as with Vulkan at 1x: more of the 3D world at the sides, menus and the HUD at their 4:3 size in the centre, fades across the whole width. A wider picture costs the software renderer more time per frame, about in proportion to its width; 4:3 stays the cheapest.
- With the software renderer, Settings, toasts and the other overlays are now visible (before, they were drawn only with the Vulkan presenter or `ILLBLEED_PRESENT=gdi`).
- README: the system requirements now come from measurements (one i7-6700K + RTX 3070): with Vulkan a 4-core CPU of about 3 GHz from 2015 or later is expected to be enough (the game holds full speed even limited to 2 cores); the software renderer is described as a fallback (at about a quarter to a third of full speed then; about half to two thirds after the speed-ups under Under the hood).
- Bug reports name the presenter and its device (report.txt `Picture:`, system.txt `Presenter:`) and why the software renderer is in use.
- Choosing Settings (or Controls) on the start screen with Enter or the pad's A button no longer also flips the first option on the page it opens: the same press switched Settings > Display > Fullscreen, so a fullscreen game dropped to a window and saved that. The choice is now done after the frame that read the press.
- Settings that apply only at the next start (Memory cards, Process priority, and switching on Check for updates automatically) say so when changed, and closing Settings with any of them changed shows a pop-up: "Restart STILLBLEED to apply: ...". Everything else in Settings applies at once.
- The mouse pointer hides over the game window while you play with the pad (the pad was the last thing used and STILLBLEED has the focus), in play, in Settings and on the start screen. It comes back as soon as the mouse moves or a key or mouse button is pressed.
- Eight more game functions are translated instead of interpreted (config/extra_functions.txt), three of them in the true ending's final boss fight; the owner's play-through of it found them. They ran correctly before, only slower.
- Accessibility > One-hit kills: a boss whose death the game checks only when it is hit (the true ending's final boss) no longer keeps fighting at 0 with an empty ENEMY bar. If it is still alive at 0 half a second after the assist emptied the bar, its HP becomes 1 and the next hit kills it through the game's own code. Bosses that die at 0 (the Queen Worm and the others) are unchanged.
- The black spikes around Eriko's face in the true ending's close-up are gone. They were her own shadow volumes reaching behind the camera, which the renderer could not rebuild; such a volume is now left out when nothing on screen is close enough to fall inside it.
- Settings' sections are tabs across the top instead of a list down the left side, so the pad's bumpers move the way they point: LB goes to the tab on the left, RB to the one on the right (wrapping around), and the LB / RB buttons are shown at the ends of the tab row. On the keyboard Tab / Shift+Tab (shown there instead) and Page Down / Page Up still switch, and a click on a tab or on either button does too. Up / Down only move through the current page's rows (and the mode buttons above the first one); Left / Right change values. The page and its description panel use the width the list had; a row of tabs too wide for a narrow window (eight with the Developer tab) gets tighter and smaller type, never cut off. Quit game moved from the bottom of the old list to the footer, beside Close (still Y on the pad, Q on the keyboard).
- Alt+Tab away from and back to the game in borderless fullscreen (or windowed) should no longer hitch. The NVIDIA driver was taking the display for itself (full-screen exclusive) whenever the borderless window had the focus and giving it back at every focus change, which held the game for 25-60 ms each time (a hitch and often an audio crackle, two frames after "[display] focus back", and in the window messages at "[display] focus lost"). The swapchain now tells the driver not to do that outside exclusive mode (VK_EXT_full_screen_exclusive, disallowed); the picture is composed by Windows, as it already was while the game was in the background. Exclusive fullscreen is unchanged. `ILLBLEED_VK_FSE=driver` brings back the old behaviour for comparison. This was there since at least v0.7.19; it looked new because from v0.7.25 the stall watch reports hitches over 25 ms (before: 50 ms).
- Fewer hitches when a 3D scene follows a light screen (a menu, a 2D screen, a pause without warm-up). The graphics card drops to idle clocks on light screens, and the first 3D frames after that took ~20 ms each on the GPU instead of ~1 ms. The game used to wait for each frame before starting the next, which made a run of slow frames and often an audio crackle. Up to 6 frames can now be queued to the GPU while the game runs on. What the game sees is unchanged. (Headless test, three 15 s idle pauses then 3D at 3x MSAA 4x, the second after each resume: time waiting for the GPU 530-680 ms -> under 2 ms in all; audio underruns 1-3 per run -> 0.)

### Under the hood
- The software renderer is about twice as fast, with exactly the same pictures (review 7's bit-exact items; every saved render list renders the same bytes at 1 and 8 threads, 4:3 and 16:9, and save-state frame dumps are identical): colour unpacks from a table of i/255 instead of four divides, the fog colours once per frame, texture wrapping with a mask, fminf/fmaxf inline, log2f(scale) once per frame, the offset colour only for draws that use it; translucent fragments put in per-pixel order by a counting sort and a short insertion sort instead of qsort (the minigame menu and other 2D screens gain most); modifier volumes visit only each row's covered run instead of the whole bounding box; reduce() copies rows at 1x. Each thread keeps its buffers between renders (bounded), and a buffer that cannot grow no longer aborts the game: that chunk is blended in list order. Every thread now renders under MXCSR 0x1F80 (the game thread's FP mode is saved and restored), so pvr_soft.c is compiled without -frounding-math, and PGO builds compile it without the profile (it was optimised as cold code, since the training runs Vulkan). Real time on the i7-6700K, 4:3 1x: 3D scenes 15-22 -> 26-38 vblanks per second (render p50 38-61 -> 21-32 ms), the 30-fps boss and true-ending scenes 25-36 -> 47-58, boot and title p95 100-111 -> 37-39 ms; the release build (llvm-mingw, PGO) is now as fast as a plain clang-cl build or a little faster (it was 3-11% slower). Saved render lists, 8 threads: 40-62 -> 20-34 ms; the minigame menu 55 -> 20 ms.
- Keys held when the focus comes back are now checked as the poll asks for each one (kbm_key_gate) instead of by a sweep of all 249 keys with GetAsyncKeyState on the game's thread right after the focus change, when each call can wait on the window manager's lock (the "Waiting/WrResource" stalls in GetAsyncKeyState). The behaviour is the same: a key held over Alt+Tab is ignored until released.
- The log says whether the swapchain disallows full-screen exclusive ("[vk] swapchain: full-screen exclusive ..."), and a change of it (entering or leaving exclusive mode) is a swapchain rebuild reason.
- Direct3D 11 presenter (runtime/src/pvr_d3d11.c): d3d11.dll loaded at run time, own ABI declarations (runtime/src/d3d11_abi.h; no d3d11.h needed), HLSL compiled once by tools/gen_dxbc.py into runtime/src/pvr_d3d11_shaders.h, flip-model swapchain with DO_NOT_WAIT presents on the emulation thread; the overlay as a premultiplied software layer. Presenter order Vulkan swapchain, Direct3D 11, GDI; ILLBLEED_PRESENT=vulkan|d3d11|gdi, ILLBLEED_D3D11_DRIVER=hardware|warp.
- The software renderer keeps the whole (widescreen) picture of each render to a framebuffer in memory, in pvr_display.c's slots (by framebuffer address plus a hash of the VRAM written, as the GPU's pictures), and the Direct3D 11 and GDI presenters show it at its aspect while the display scans that framebuffer out unchanged; CPU drawing over it falls back to the native scan-out. VRAM still gets the native 640x480 centre, byte for byte as before (golden hashes unchanged). Frame dumps' `_high.bmp` (ILLBLEED_DUMP_HIGH) and bug-report screenshots use it too. `pvr_set_wide_lock` / `pvr_wide_locked` are removed. `ILLBLEED_SOFT_SCALE=N` (1..4, default 1) renders the software renderer's displayed picture at N x (environment only: about N*N times the cost).
- Renderer choice and the Vulkan crash guard (runtime/src/rendersel.c): ini keys renderer and vulkan_crashed, the marker <ini>.vulkan-starting, ILLBLEED_VK_GUARD; a Vulkan swapchain that fails at the first picture switches to the software renderer. The overlay's renderer checks no longer initialise Vulkan (pvr_vk_backend) when the software renderer was chosen.
- Renders in flight: up to `ILLBLEED_GPU_INFLIGHT` Vulkan renders (1..6, default 6; 1 = the old one at a time) are submitted before STARTRENDER waits. Each has its own command buffer, fence, buffers, descriptor pool and texture-staging range. Anything that could observe VRAM completes all pending renders, oldest first, so frame dumps, status logs and hashes are identical to before. The log's exit line counts why renders were completed and how many were in flight.
- GPU timestamps around every render: `[vk] render fence wait X ms (GPU time Y ms; ...)` is logged for waits of 8 ms or more (at most 10 lines in 10 s). `[stall]`/`[stallwatch]` lines and the frame log (`gpu_time` column) carry the GPU time too.

### Docs
- README: System requirements rewritten as a clear minimum for full speed (60 frames per second): a Vulkan 1.3 GPU (NVIDIA GTX 750 / 900 series or newer, AMD Radeon RX 400 or newer, Intel 6th-generation Core graphics or newer; Kepler GTX 600/700 and AMD GCN 1-3 cards stop at Vulkan 1.2 and are named as not enough) plus a 4-core CPU of about 3 GHz from 2015 or later, with the tested PC named and the rest marked as estimates. The software renderer is described as a fallback for PCs without a usable Vulkan GPU, with its measured speed after the speed-ups. A controller is recommended (keyboard and mouse work, but the game's own menus don't take mouse clicks yet).

### Tests
- test_rendersel (the decisions, option spellings, presenter order, marker), test_d3d11 (hidden window, hardware and WARP: 1:1, letterbox, area filter, gamma, overlay blend), test_d3d11_abi (MSVC / clang-cl: d3d11_abi.h against the Windows SDK), test_settings (the renderer keys and their partial save).
- test_kbm: kbm_key_gate (a key held over the focus change stays up until released; a key up then is not touched; only the keys asked are marked).
- test_display: dm_fse_disallow (windowed and borderless disallow, exclusive leaves it to the driver, ILLBLEED_VK_FSE overrides).
- prerelease_check: a new stage, trueend, from two owner states of the true ending (testdata/, never committed; a WARN without them, a FAIL in --release). Eriko's close-up: ILLBLEED_MV_LOG must count its near-clamped shadow volumes dropped and none left as they are, and the close-up frames must equal those rendered without modifier volumes, byte for byte (fails with ILLBLEED_MV_NEARCLIP=0 and on a v0.7.30 build); then the cut into the fight. The final boss's first phase: with One-hit kills on, a real hit zeroes it, it stays alive at 0, HP 1 after 30 frames, the next hit 1 -> 0 and the game's own death, then the second phase starts. No run may fall back to the interpreter. About 10 s.

## v0.7.30 (2026-12-11)

Fixes from review round 6 (no blockers; the nits that were cheap to fix).

### Player-facing
- Settings > Saves: a card whose file is there but cannot be read right now (another program, such as a sync tool or a virus scanner, has it open) says so, instead of showing the card as having no file. Back up and file deletion say the same and do nothing.

### Under the hood
- A new memory card file is created exclusively: if a file appears between the check and the create (a sync tool restoring it), it is left alone and the game uses a blank card in memory for that run. Before, it would have been emptied.
- The log names a card file of the right size that cannot be read as unreadable, not as "not a VMU image".
- `tools/make_release.py` also refuses a profile that still has a record `tools/pgo_build.py` leaves out (`PROFILE_DROPPED`, now `pvr_ta.c:ta_f32`), so a profile made some other way is held to the same recipe.

### Tests
- test_vmufs: a held card file is shown as locked (not missing) in Settings, Back up refuses it with the reason, and it shows normally once released.
- test_gate: the profile guard refuses a record that DROP_RECORDS leaves out.

## v0.7.29 (2026-12-11)

### Player-facing
- A memory card file that is there but cannot be opened at start-up (another program, such as a sync tool or a virus scanner, holds it for a moment) is no longer replaced by a blank, formatted card. The game gets a blank card in memory for that run, its saves are not kept, and the file is left as it is (as for a file of the wrong size). Before, the file was emptied and formatted.
- A restore or deletion staged in Settings > Saves for a card whose file cannot be read at that start now fails with "Memory card X was left as it was: the card's file cannot be read." and writes nothing. Before, a staged restore replaced the card without first keeping the old card in `saves\backups`.
- Staging the deletion of a file whose name ends another staged name (AA.DAT, then A.DAT) stages both. Before, the second was reported as staged but skipped.
- The memory-card message at start-up gets its full 8 seconds from the first frame STILLBLEED shows, so a slow start no longer uses up the time before it is seen.
- A staged card change that failed shows its message in red, like other failures.
- With `ILLBLEED_VMU` set, the start-up message names the backups folder beside those cards instead of `saves\backups`.
- Settings > Saves: for a card the game has in memory only, "Back up" says it copies the card's file as it is on disk.
- Settings > Help > Developer mode, switched while a display change is waiting for Keep, is saved when Settings closes, so the settings file never gets a display mode you have not kept.

### Under the hood
- Static functions have unique names across `runtime/src` (reproducible builds: the linker's profile sort orders same-named functions at random). After the v0.7.28 release commit, `file_exists`, `file_size`, `ieq`, `put`, `run_job`, `trim` and others were renamed (e6934c8); now the last ten shared names are renamed too (`bcd`, `clamp01`, `f32`, `put16`, `put32`, `rd16`, `rd32`, `rdf`, `smooth`, `wrf`, all inlined so far). Renames only; the golden hashes are unchanged. Renamed static functions lose their PGO profile records, so the profile should be retrained after renames.
- After the v0.7.28 release commit, the release scans allow the owner's setup icon by its exact path (`tools/setup/setup.ico`; 90d4cfd) and still scan for the game's icon.
- Memory cards: a backup copy counts as written only when both file sizes can be read and match; the card file is told apart from a missing one by `errno == ENOENT` on the same `fopen`.
- `ILLBLEED_G2_COST=hw`: a save state frees the G2 bus as a load does, so the run that continues after a save and a load of that state behave the same.
- `tools/oracle/flycast_capture.py` and `tools/dc_timing_probe/flycast_run2.py` have no machine-specific default paths: `--flycast` and `--gdi`, or `ILLBLEED_FLYCAST` and `ILLBLEED_GDI`. Neutral example names in two bug-report comments; the probe 5 transcript no longer names local photo files.
- Docs: three hardware measurements (`sh4_sq_vram`, `dma_ch2_tex`, `ta_sq`) are "queued" again, since `ILLBLEED_G2_COST=hw` charges only G2 DMA and G2-area accesses; HARDWARE.md 3.9's Maple frame is "about" 202 + 3 x 1028; THIRD_PARTY_NOTICES.md says the setup icon is the owner's own artwork; leftover mentions of the removed Back + L x5 combo are gone.

- The release build's PGO profile is retrained on the renamed code (the v0.7.28 profile still named the hot audio and display functions by their old names, so those went unoptimised). `tools/pgo_build.py` leaves `pvr_ta.c:ta_f32`'s record out of the merge (`DROP_RECORDS`): with it the Queen Worm fight ran 0.43 ms slower per frame; without it every A/B scene is within 0.04 ms of the previous profile.
- `tools/make_release.py` refuses a profile with no record, or a zero count, for the hot static functions in `PROFILE_HOT_STATICS` (`av_fetch`, `av_field`, `ao_put`, `rl_mix64`), so a profile trained before a rename cannot ship silently.

### Tests
- `static_names_unique` (ctest, `tools/check_static_names.py`): fails when two `.c`/`.cpp` files in `runtime/src` define a static function with one name.
- test_vmufs: a card file held open with no sharing is not formatted over (the unit is memory-only, the file byte for byte as it was); a file that is really missing is still created and formatted; a staged restore and a staged deletion to a held file both fail with "the card's file cannot be read", make no backup and leave the file as it was; AA.DAT then A.DAT are both staged and both deleted; the start-up message names `ILLBLEED_VMU`'s backups folder.
- test_settings: `hostopt_developer_set_unsaved` switches developer mode without writing the settings file until the next save.
- test_gate: `test_profile_records` covers the profile parser and the guard's verdict.
- test_padcombo: the unused `g_t` clock is gone.

## v0.7.28 (2026-12-10)

### Player-facing
- STILLBLEED.exe (the setup and launcher) has its own icon: a disc and a katana in the STILLBLEED orange, with a transparent background. The game itself keeps the icon made from your disc's memory-card save icon.
- Settings > Saves: a deletion or restore staged for a memory card that is not plugged in this time (shown because its file exists) is now done at the next start like the others; before, it was only done for the cards plugged in, so it never happened while the page kept promising it.
- A restore over a card file that is not a 128 KiB card image now keeps that file, byte for byte, in `saves\backups` (`<card>-<time>-before-restore.bin`) before replacing it; before, it was overwritten with no backup.
- When the game cannot use a card's file (the wrong size, or it cannot be created), Settings > Saves says the card is a blank one in memory whose saves are lost on closing, shows the file as not a card image (with its size), and "Back up" copies the file itself instead of the blank card.
- Several staged card changes done at one start make one message (failures first) instead of several where only the last showed. On-screen messages can be longer before they are cut (480 characters, was 160).
- The first window is kept within 90% of the screen's work area in height as well as width, same shape (4:3 at 150% scaling on a 1080p screen was taller than the work area).
- Developer mode has a plain switch: Settings > Help, Show advanced options, then Developer mode (saved). The pad combo (hold Back, press L five times) is gone: Back + L is now a chord like any other (Settings closes again, L still does not reach the game). Shift+F1 with developer mode off points to the switch.

### Under the hood
- Opening a memory card reads or creates its file before taking the image lock; the lock covers only the copy into memory (no file I/O under it, as the lock's comment says).
- `ctest` on its own is headless: the tests that start the game or run its translated code (golden_boot_to_gameplay, savestate_roundtrip, headless_no_window, vmucards_save_b1, test_gdfs) set `ILLBLEED_WINDOW=0`, `ILLBLEED_HOST_INPUT=0`, `ILLBLEED_AUDIO=null` through CMake's ENVIRONMENT property. (golden.py and savestate_roundtrip.py start the game with their own fixed environment instead, `ILLBLEED_WINDOW=0` and `ILLBLEED_AUDIO=0`: no window and no sound either.)
- `config/extra_functions.txt` drops 0x8C0EA7F0: it was never code but a float literal (0x3B800000, 1/256) that the routine at 0x8C0EA6B4 addresses with `mova` and loads with `fmov.s @r0,fr4`. The translator's output is unchanged (it already skipped it); `check_extra_functions.py`'s NOT_CODE list is empty again.
- `ILLBLEED_G2_COST=hw` (environment only, off by default; the golden hashes are unchanged): the G2 bus costs measured with probe discs 4 and 5 (G2 DMA 26.5 / 39.7 CPU cycles a byte; SH-4 writes to sound RAM and the AICA posted at 104 / 160 cycles of bus time, reads 253 / 181, G2 FIFO status busy while a write is pending). With it the probe harness reproduces disc 5's sound RAM clear page within 3.5% per row and the boot-time sound RAM clear takes 295 ms (the console's ~303; default 100). For a later playtest-gated change together with `ILLBLEED_ARM_COST=hw`.
- Probe disc 5's hardware run: transcript, analysis (`tools/dc_timing_probe/results/probe5_analysis.md`), docs/HARDWARE.md (3.4, 3.5, new 3.9 Maple bus DMA). The Maple DMA stays instant on purpose: on the console the game reads the previous field's pad answers (its Maple frame takes 3.3 ms, the game reads the pad 0.3-0.65 ms after vblank), so ours has one field less input latency.
- The release's PGO profile is retrained on the 1.0 code with the shipped llvm-mingw toolchain, on more of the game: steady play from every test save (all six attractions' areas, bosses, the minigame, the finale) and every pre-release check route (Settings overlay, map, shop, quick save/load). Same speed as before almost everywhere (work p50 within 0.05 ms); the Queen Worm fight's frame work drops 8% (5.58 -> 5.14 ms), which the old profile had made slower than no PGO at all.
- `tools/perf_check.py --help` works again (an unescaped % in a help string).
- `tools/pgo_build.py` and `tools/perf_check.py` keep a fixed 16:9 aspect rather than Enhanced's Auto, with a comment why: headless, Auto follows the primary display, so training and timings would depend on the machine.

### Tests
- test_aica: `ILLBLEED_G2_COST=hw` charges 7 x 104 for 8 back-to-back sound RAM writes, reports the G2 FIFO busy (17 cycles) while a write is pending, makes a read wait and cost 253, paces 16-bit AICA writes by 160; off, the same accesses cost nothing.
- test_vmufs: a deletion staged for card B1 with one card plugged in is done at start-up; a 1000-byte C1 file is backed up as it is and kept byte for byte before a restore replaces it; three results make one message with the failure first, one result its full message, none no message; a card opened in memory only reports `mem_only` and its file.
- test_settings: `hostopt_developer_set` turns developer mode on and off (also off from `--dev`), saves it, and reports the source "Settings".
- test_padcombo and prerelease_check `padback`: Back + L (ten LB presses, six LT pulls, fast or slow) is a chord only; developer mode never changes.

## v0.7.27 (2026-12-10)

### Player-facing
- The first-launch welcome screen drops the STILLBLEED wordmark and WELCOME heading (the title already shows behind it) and uses larger text for the two choices and the note below them.
- Custom settings from before v0.7.26 turn on `minigame_stick_dpad` (its Enhanced value) instead of leaving it off; a value already in the file is kept.
- On-screen messages (quick save / load and other notes) are smaller (text about 80% of the size) and sit at the top of the screen, centred just above the Horror Monitor, so they no longer cover the character, the life, pulse and adrenaline gauges, subtitles or dialogue boxes. The place follows the picture at every aspect ratio and window size (the HUD stays 4:3 in the middle).
- Settings has a Quit game entry at the bottom of the section list (or Y on the pad, Q on the keyboard). It asks "Quit STILLBLEED? Progress since your last save is lost." with Cancel selected; B, Back or Esc cancel. Quit closes the game the same way as the start screen's Quit and the window's close button (settings saved, memory cards and the log written).

- **Ultrawide screens: 32:9 and Auto aspect.** Settings > Display > Aspect
  ratio adds 32:9 (super-ultrawide, e.g. 5120x1440) and **Auto**, which
  matches your screen in fullscreen, or the window's shape in a window
  (followed as you resize it), from 4:3 up to 32:9; the row shows the ratio
  in use, e.g. "Auto (2.39:1)" on a 3440x1440 screen. Enhanced now uses Auto:
  on a 16:9 screen that is exactly the 16:9 picture it had before (an
  `illbleed.ini` saved as Enhanced with 16:9 moves to Auto and stays
  Enhanced), and on an ultrawide it fills the screen. Wider shows more of the
  game's 3D world at the sides; the HUD, menus, the map, VISITOR STATUS and
  the videos keep their 4:3 size in the centre. Checked at 21:9 (3440x1440)
  and 32:9 (5120x1440) in the park, attractions, three boss fights, the map,
  VISITOR STATUS, the finale and the Settings, brightness and toast screens:
  no parts of the world missing at the edges. `illbleed.ini` key `aspect`
  takes the new values `32:9` and `auto`; the old values are unchanged.
- **The bonus minigame keeps its shape at widescreen.** Its menu's background
  (the gradient and the rows of birds) was stretched sideways at every aspect
  wider than 4:3 while the menu panel and the play field kept their 4:3
  shape; the whole minigame is now 4:3 in the centre, as its play field was.
- **A window for a wide aspect fits on the screen.** With 21:9 or 32:9 chosen
  in a window on a narrower screen, the window was made wider than the
  screen; it is now at most 90 % of the screen's width, keeping its shape,
  and centred.
- A quick save or load that worked shows the game's own memory card save icon for 1.5 s above the Horror Monitor instead of a message: an orange frame when saved, a purple frame when loaded, fading in and out, the frame beating once as it appears. The icon is read from your copy of the game at start-up (the one setup makes the desktop icon from; nothing of it is in STILLBLEED itself); without it the message shows as before. A failed save or load, and every other message, still shows text. Settings > Saves > **Quick save / load indicator** chooses Icon (default), Text or Off (`illbleed.ini` `save_indicator = icon | text | off`, `ILLBLEED_SAVE_INDICATOR`).
- Settings rows, section headings, the section list and the description panel are spaced about 25% tighter (row 34.5 instead of 46 px at 720p, description line spacing 1.4); text sizes are unchanged.

### Tests
- `prerelease_check.py` stage `quit`: Settings > Quit game asks; Cancel keeps Settings and the game; Quit exits with code 0 through the exit handlers. `ILLBLEED_OVERLAY_TEST=quit` screenshots the question.
- `ILLBLEED_OVERLAY_TEST=toast` with `ILLBLEED_OVERLAY_TEST_ICON=save|load` screenshots the quick save / load indicator (`ILLBLEED_OVERLAY_TEST_ICON_T=<seconds into it>`, default 0.8). The icon is read from the boot file of the run; nothing of it is in the repository.

## v0.7.26 (2026-12-10)

### Player-facing

- **The left stick works in the bonus minigame.** In the minigame you start
  after a clear (X + A on Options) the bird moves only with the D-pad, so
  the stick and WASD did nothing in its play (its menus already took the
  stick); only the D-pad or the arrow keys moved it. With
  "Left stick in the bonus minigame" (Settings > Controls > Movement; on in
  Enhanced, off in Original) the stick and WASD also press the D-pad there,
  in 8 directions past a dead zone, together with the D-pad. Only that
  minigame is affected. `illbleed.ini` key `minigame_stick_dpad`.
- **A plain no-warranty notice.** The README's opening note now says that
  STILLBLEED is provided as is, without warranty of any kind, and is used at
  your own risk (as DISCLAIMER.md and the MIT licence already did). Setup's
  first screen shows the same short notice before anything is installed (no
  extra click), and Settings > Help has a new About section with the version,
  the notice and the licence (MIT; LICENSE and THIRD_PARTY_NOTICES.md are in
  the install folder).
- **Memory cards** (Settings > Saves): plug in 1, 2 or 4 memory cards (A1, B1,
  C1, D1; each its own file in the saves folder). Illbleed's save and load
  screens let you pick the card, so up to four cards hold three saves each. The
  page lists what is on each card (Illbleed's saves with who, where and money;
  other files; free blocks), backs a card up to `saves\backups`, restores a
  backup and deletes a file, each with a confirmation. A restore or a deletion
  is done at the next start, before the game reads the card, with the card as
  it was backed up first. **Open saves folder** shows the folder in File
  Explorer.
- **No slowdown on the results screen after the credits** ("Total Money /
  Total Time") at high internal resolutions. At 3x and 4x the screen dropped
  frames for as long as it was shown, with a hitch and crackling sound when it
  appeared; it now runs at full speed. Menus such as the minigame menu draw
  faster too.

### Under the hood

- **Translucent 2D screens skip the per-pixel lists.** When every translucent
  triangle of a frame lies at one depth (2D screens: menus, the results
  screen), the per-pixel order is the same at every pixel, so the Vulkan
  renderer draws the triangles in that order with hardware blending instead of
  collecting them in per-pixel lists. The results screen stacked 34 million
  list fragments a frame at 3x (60 million at 4x), overflowed the 512 MiB list
  buffer on its first frame (regrown to 1.3-2 GiB, a 100 ms frame) and took
  13-31 ms of GPU time a frame; drawn in order it takes 0.7 ms at 3x and 1.3 ms
  at 4x MSAA 4x (RTX 3070). Hardware blending rounds slightly differently from
  the list resolve: 1-3 levels out of 255 on some pixels of those frames,
  within the renderer tests' tolerance. `ILLBLEED_OIT_ORDER=0` keeps the lists
  for comparison. The software renderer now gives flat translucent triangles
  their exact depth in its per-pixel sort (floating-point noise broke ties
  between layers at the same depth); a new test_gpu scene checks flat layers
  with ties against the independent model, and the in-order drawing against
  the lists.

### Under the hood

- **Eleven more routines are translated instead of interpreted.** The
  attraction 7 Cashman spider kill (0x8C017E2C, an enemy action routine),
  the finale and true-ending scenes (0x8C03672E, 0x8C02C8E0, 0x8C02C95E,
  0x8C04341E, 0x8C02B2F6) and earlier play sessions (0x8C05DEE0, 0x8C02B9D0,
  0x8C036708, 0x8C024E9C, 0x8C039FC8) logged "[interp] no translated
  function". Each is a whole routine reached only through a pointer in a
  data table or stored into an object, so it is added to
  `config/extra_functions.txt` like the earlier ones; no other generated
  function changed. `ILLBLEED_SHADOW` on the Cashman kill, the Oh-No Man
  results screen and the true ending compared the translated code with the
  interpreter on every call of the five reached there that it can check
  (30,747 calls, no differences; 0x8C03672E, also reached, writes a
  hardware register, so its one call cannot be checked), and none of those runs fell back to the
  interpreter any more. The new
  ctest `extra_functions_translated` fails when any entry of that list is
  missing from the generated code (a stale `build-gen`).

## v0.7.25 (2026-12-10)

### Player-facing

- **Alt+Tab no longer opens or closes the map.** Releasing Alt before Tab
  brought the focus back with Tab (Map by default) still down, so the map
  opened, and the next switch closed it. Keys already down when the game
  window gets the focus back are now ignored until released.
- **A new Settings screen.** Settings (F1, or Back on the pad) has a new
  look: dark, with an orange accent, larger text that scales with the window
  and stays sharp at 4K, and the game dimmed behind it. Sections are listed
  down the left: Display, Controls, Audio, Gameplay, Assists (formerly
  Accessibility & Assists), Saves and Help. Every option is a full-width row
  with its value on the right. The pad and the arrow keys move between rows,
  and Left / Right change the value. An orange frame marks the selected row,
  and a panel beside it (below it at 4:3) explains what it does, replacing
  the old hover tooltips. Technical options (translucency sorting, shadows,
  VSync, texture filtering, the performance readout and frame graph,
  process priority, the audio limiter and effect DSP, camera follow timing)
  are under "Show advanced options" at the end of each page. Nothing was
  removed and `illbleed.ini` keys are unchanged. Rumble strength is under
  Controls only. The footer shows the buttons and keys that work and
  "Saved"; the ini's path is under Saves and Help.
- **Assists ask once.** Closing Settings after switching an assist on shows
  "Assists change the game". Keep changes (A / Enter) keeps it; Undo them
  (B / Esc) switches back off only what you turned on in that visit.
  Settings are saved after the answer.
- **A start screen.** The game opens on a STILLBLEED screen with Start,
  Settings, Controls and Quit. The game waits there until Start (it has not
  started running yet, so nothing is missed). `start_screen = 0` in
  `illbleed.ini` (or `ILLBLEED_START_SCREEN=0`) skips it.
- **A new first-launch screen.** Original and Enhanced are two large cards,
  chosen with the pad, keys or mouse; the brightness calibration follows as
  before, restyled to match.
- **On-screen messages match.** Messages such as "Quick saved" and the
  bug-report confirmation now appear in a dark rounded box just above the
  game's bottom HUD, in orange (red for a failure), and fade in and out.
- **The mouse scrolls the map, and its buttons work like a PC map.** With
  the mouse captured, moving it on the map (Tab / M, or VISITOR STATUS >
  MAP) scrolls the map smoothly, following the mouse in the same direction
  as the stick (the stick and D-pad scroll at one fixed speed; the mouse
  sensitivity sets the mouse's). The map stays inside its edges as with the
  stick, the stick and D-pad win when both are used, and none of the
  movement turns the camera when you return to play. On the map and in
  VISITOR STATUS the right mouse button is now Back (closes the map at once,
  leaves VISITOR STATUS or its page) and the other mouse buttons do nothing;
  before, the left button (action) closed the map and the right button
  (first person, R) zoomed it. A click there never reaches play after the
  map closes (it is ignored until released). The wheel still zooms; the
  keys and the pad are unchanged.
- **In-game updates.** Settings > Help has **Check for updates**. It asks
  GitHub for STILLBLEED's newest release and, if that is newer, shows the
  version and its release notes with **Download and install** and **Not
  now**. The download runs in the background while you play. It is checked
  against the release's `SHA256SUMS.txt`; a wrong hash, a redirect to another
  site, a size or TLS error or a bad zip entry means nothing is installed.
  **Install now and restart** closes the game, and a small window rebuilds it
  with the new release's setup from your installed game data, checks it and
  starts it again. Your saves, quick saves, settings and bug reports are
  kept. If any step fails, the old version is put back and starts, and
  `game\logs\update.log` says why. Nothing goes online unless you press the
  button or tick **Automatically check for updates** (once a day at start-up,
  off by default): setup's window and console offer it, unticked, and so does
  the game's first start when setup didn't. A check sends only the user agent
  `STILLBLEED-updater/<version>`. A game installed by a launcher
  (RecompLauncher, Quiver) says the launcher updates it, and until the
  release page is published the button says that updates will come from
  there. Setup has `--update` (no questions; the installed game data is
  reused and never rewritten) and `--update-check on|off`, and `STILLBLEED.exe`
  has `--apply-update`. The test hook that points the updater at a local server
  is compiled into the tests only, never into the game. New tests: `test_updater`, `test_update_flow` (a local
  HTTP server), `test_apply_update`, and update cases in `test_setup_flow`.

### Under the hood

- **The shadow checker now covers the store queues, so every Ninja draw is
  verified.** `ILLBLEED_SHADOW` used to abandon any call that wrote the
  store queues or QACR, which skipped all vertex and TA code. The shadow
  interpreter now keeps its own SQ0/SQ1 and QACR0/1 (byte, word and long
  stores, both queues, QACR also through its area-7 mirror); a burst to main
  RAM is a logged RAM write, a burst to the TA, the YUV converter, the
  direct texture path or texture memory is recorded, and the translated
  run's bursts are recorded on their way out (`sh4rt_sq_tap`, NULL outside
  a check). Burst sequences, queue contents and QACRs must match; reports
  show the first differing burst, and case files (v2) carry the queues for
  `--shadow-replay`. `ILLBLEED_SHADOW_FAULT=sq` is a positive control, and
  the new ctest `test_shadow` checks faithful and faulty translated twins.
  With it, `ILLBLEED_SHADOW=all` over five save-state fixtures (300 vblanks
  each) and the boot-to-gameplay route (1300 vblanks) compared 23.3 M calls
  with 0 mismatches, including 11.8 M TA bursts and 12.3 M store-queue
  bursts to RAM. Nothing
  changes with the checker off (golden hashes unchanged).

## v0.7.24 (2026-12-10)

### Player-facing

- **The mouse stays captured on the map and VISITOR STATUS.** With the
  mouse captured in play, opening the map (or VISITOR STATUS) used to free
  the cursor and show it. These are pad screens, so the cursor now stays
  hidden and inside the window there: moving the mouse does nothing (and
  is not saved up to turn the camera when you return to play), the mouse
  buttons still act as their bindings, like the keys, and the wheel still
  zooms the map. The Settings screen (F1), Esc in windowed mode and
  switching to another window still free the cursor as before.
- **A tidy brightness calibration screen.** The title and explanation used
  to sit in a corner, with the explanation one long line running off the
  left edge of the screen. Everything is now centered: a large title, the
  explanation wrapped under it, the three symbols and their labels, then
  the gamma value, its bar and the buttons as one block, and the key help
  at the bottom. It fits without clipping from 640x480 to 3840x2160. The
  screen is black to its corners (no game picture at the rounded edges,
  no performance readouts over it). The symbols' levels, the gamma and the
  controls are unchanged.
- **Spot hints: the unbuilt Guided placeholder is gone.** Accessibility &
  Assists no longer shows the greyed-out "Spot hints: Guided (coming
  soon)" checkbox; Off and Subtle remain, and Subtle works as before. An
  old `spot_hints = guided` in `illbleed.ini` (or `ILLBLEED_SPOT_HINTS`)
  loads as Subtle and is saved as Subtle.
- **No hitch after closing Settings.** After the Settings screen had been
  open for a while (15 s or more), the first frames of play were slow:
  renders of 25-56 ms instead of about 1 ms, a visible hitch and often an
  audio dropout, also when a bug report (F12) was taken right after. While
  the game is paused only the menu is drawn, so the graphics card drops to
  its idle clocks and takes a moment to come back. Closing Settings now
  keeps the game paused for a moment longer (usually a few milliseconds, at
  most 0.4 s; the first time in a session the whole 0.4 s) while the
  graphics card is given work of its own until it runs at full speed again,
  and only then does the game resume.
- **Fewer hitches when switching windows in borderless fullscreen.**
  Windows tells the game, when another window takes or gives back the
  focus, that its presentation is no longer ideal; the game used to tear
  down and rebuild its swapchain each time, which could stall a frame for
  about 30 ms. It now keeps presenting unless the window's size really
  changed.
- **One-hit kills: every ring of the attraction 6 boss dies in one hit.**
  The Toy Hunter is eight rings sharing one ENEMY bar, and one of them
  (the ring the bar's pointer names) was left to normal damage: it took
  four shots while the other seven died in one. Each ring now dies on its
  first damaging hit, and the boss is defeated by the game itself as
  before. Single-part bosses (the Queen Worm, Killerman) are unchanged.
- **One-hit kills is no longer marked experimental.** The checkbox is now
  just "One-hit kills" (the `cheat_one_hit_kill` setting is unchanged), and
  its tooltip says what it does: "Any hit that does damage defeats an
  enemy. Bosses made of several parts need each part hit once. Hits the
  game blocks (armour, stagger) still don't count. Damage to you is
  unchanged."

### Under the hood

- **New log lines for hitch reports.** `[pvr] GPU warm-up after the pause:`
  (batches, time, first and slowest batch), `[vk] presenter: swapchain
  rebuilt (<reasons>) ... in N ms` and the start and end of a kept
  "suboptimal" streak, `[display] focus lost / focus back (<mode>) at vblank
  N` in every display mode (was exclusive only), `[pvr] slow vblank N:` with
  the parts of a vblank's own work of 15 ms or more (render sync, scan-out,
  report picture, window messages, overlay, present), and `[vk] <image>
  made again at WxH: N ms` / `[vk] device buffer ... made in N ms` for
  render-target reallocations of 2 ms or more. Image reallocations (picture
  slots, depth, multisampled images) now count as GPU reallocations on
  `[stall]` lines, as device buffers already did.
- **The stall watch samples from 25 ms in play.** With the game window
  open the `[stallwatch]` threshold is 25 ms (headless runs keep 50;
  `ILLBLEED_STALLWATCH_MS` overrides both), and the watcher polls every
  4 ms and samples every 10 ms at first, so the 25-60 ms stalls of a play
  session get samples (most of v0.7.23's 50-60 ms ones said "no sample").
- **`ILLBLEED_GPU_WARMUP=<ms>`** (default 400, 0 off) is the warm-up's
  budget, and **`ILLBLEED_TEST_PAUSE=<s>@<vblank>[,...]`** pauses a
  headless run as Settings would and resumes through the same path, for
  measuring it.
- **Two routines of the attraction 6 boss fight are translated.** The
  rings' 0x8C0177E8 was interpreted at run time in the v0.7.23 play-test
  ("[interp] no translated function"), and 0x8C020662 in a headless run
  of the fight left to go on without the assist; both are now in
  `config/extra_functions.txt`. The prerelease boss stage gains a ring
  check (`--rings-state`, `testdata/attraction6_boss.ilbstate`): with the
  assist on all eight rings are armed and each first hit kills; off, no
  writes. v0.7.23 fails it.
- **Tooltips in overlay screenshots.** `ILLBLEED_OVERLAY_TEST_HOVER=<widget
  label>` puts the mouse over that widget before the headless menu
  screenshot, so its tooltip can be checked.

- **Truthful mouse capture log lines.** `[kbm] mouse captured` is now
  logged when the cursor is really taken (with the reason: `click` or
  `menu closed`), not at every click: v0.7.23 logged "captured" for clicks
  on the map, which never captured, and so a log could show several
  "captured" lines and no "released" one. `[kbm] mouse released (<reason>)`
  is logged once whenever the cursor is really freed. The capture decision
  is a pure function (`kbm_capture_mode`, kbm_core.c) with a unit test.
- **Overlay screenshots at any window size.** `ILLBLEED_OVERLAY_TEST_SIZE=WxH`
  draws the overlay test's menu frames at that size (over the picture
  stretched to it), so layouts can be checked from 640x480 to 4K headless.

## v0.7.23 (2026-12-10)

### Player-facing

- **Reproducible builds: you can check the game setup built.** Every
  install of a release from the supported disc now gives a byte-identical
  `game\illbleed.exe`, on any PC and in any folder. Setup compares it with
  the release's official SHA-256 and says "Your build matches the official
  build exactly (SHA-256 ...)"; the release notes publish the SHA-256, and
  the README says how to check it yourself. If a build ever differs, setup
  warns and asks for the log, and still installs the game when its
  start-up check passes (that check, not the hash, is what stops a broken
  build).

- **The game has its own icon:** `illbleed.exe`, its window, the taskbar
  and Alt+Tab show Illbleed's VMU save icon instead of Windows' default
  one. Setup takes it from your disc while it builds the game (like the
  game's code, it is never in the download) and turns it into a sharp,
  pixel-for-pixel Windows icon at every size from 16 to 256 pixels. If it
  cannot, the game installs and works as before with the default icon, and
  `game\logs\setup.log` says why.
- **Brightness calibration (Settings > Display):** Illbleed is very dark and
  was made for CRT televisions. "Calibrate brightness" shows three dark
  symbols on black; adjust with Left / Right (D-pad, left stick, arrow keys)
  until the middle one is barely visible and the right one cannot be seen,
  then A / Enter to keep it or B / Esc to cancel. It is also offered once
  after the first-launch question. The Gamma slider next to it sets the same
  value, 0.60 to 1.80; 1.00 (the default in every mode) leaves the picture
  exactly as before. The curve (out = in^(1/gamma)) keeps black and white
  where they are and brightens or darkens the dark and middle tones, so
  highlights never clip. It changes only what your screen shows, in a
  window, borderless and exclusive fullscreen alike, in Original too; the
  game, its saves and bug-report screenshots are not affected (the report
  records the gamma).
- **Stick camera sensitivity (Settings > Controls):** how fast the right
  stick turns and tilts the camera and the first-person free look, 0.25x
  to 3x (replaces "Camera speed"; an old setting is kept). The mouse keeps
  its own sensitivity. Neither this nor the gamma is part of a preset:
  switching between Original and Enhanced keeps them.

### Developer-facing

- **Reproducible builds.** Two causes made installs of one release differ
  (v0.7.22: install `f7e09dc2...`, reference `10603617...`; the two are
  meant to be equal, same setup, flags, profile and toolchain):
  - setup's compiles recorded the work folder: the bitcode keeps the
    compilation directory next to the source name even without `-g`, so
    every object differed between two installs. Setup now passes
    `-ffile-compilation-dir=.`.
  - ld.lld 23's call-graph profile sort keys its order by symbol name,
    filled from a map keyed by heap address: of two functions with one
    name, a random one's place wins and both move there. Every differing
    link of identical inputs moved one such group (two `grow`, three
    `init`, three `now_ms`) and nothing else. The twelve twins in the
    runtime are renamed (shadow.c renames interp.c's statics for its copy;
    `arm7_exec.h` suffixes its helpers with the includer's `ARM7_EXEC_TU`,
    which `arm7_recomp.py` now emits).
  - Not causes: the time stamp (already `--no-insert-timestamp`), the
    `.buildid` (a content hash), `--thinlto-jobs` (-j1 to -j4 give the same
    bytes), `__DATE__`/`__TIME__` (unused), the windres icon object
    (byte-identical), the profile's path, the translation (identical).
- make_release fails a reference exe with a function name twice
  (`function_twins`, from the COFF symbol table; the mingw CRT's
  `__pformat_*` are allowed), and writes the official SHA-256s into the
  release notes. Setup reports the match ("Your build matches the official
  build exactly (SHA-256 ...)"; a mismatch warns, the boot check still
  decides) and records `official_exe_sha256` / `exe_matches_official` in
  `build.json`. The gate's install runs at another job count (`--jobs` - 1)
  and fails unless its exe equals the recorded SHA-256 and setup said so;
  `gate-record.json` keeps it as `illbleed_exe_sha256`.
- Verified on a scratch gate (v0.7.90 test tag, all steps PASS): the
  reference build (ASCII folder, -j2) and the gate's install (non-ASCII
  folder, own cache, -j1) both `fd2b0c8e...`; a third install half an hour
  later (a folder with a space, -j2, disc in place) the same; a Fast setup
  build at -j3 reusing that cache equal to the reference Fast build. Speed
  unchanged: perf_check graveyard work p50 5.45-5.46 ms against 5.46-5.48
  for v0.7.22; release-mode loaded p50 5.71 against 5.73 ms.
- `tools/setup/vmuicon.c`: finds the icon in `1ST_READ.BIN` (the copy of
  `ILLBLEED.SAV` with the palette and bitmap in front of it, confirmed by
  the save code's literal pool) and converts it to a multi-size .ico (BMP
  up to 64, PNG for 128 and 256, nearest-neighbour, palette alpha as
  alpha); setup embeds it with the toolchain's `windres` as resource 101,
  and the game window sets it with `WM_SETICON`. New test
  `test_setup_vmuicon` (a made-up icon); `test_setup_flow` checks the
  fallback on a disc without an icon.
- Release hygiene: make_release refuses `.ico` / `.res` files in the
  package, requires the icon in its reference exes, and scans the package
  and every file in git for the icon (the raw VMU bytes from the disc and
  every image of the reference install's .ico). The gate checks the
  installed exe has `RT_GROUP_ICON` and that the zip holds no icon file.
- The gamma is a compute pass on the presenter's output-size picture
  (`pvr_present_gamma.comp`, a 256-entry table from `hostopt_gamma_lut`),
  after the area filter or the enlarging blit and before the copy into the
  swapchain; at 1.00 it is not recorded at all. Guest VRAM, the framebuffer
  write-back, golden hashes and frame dumps' native and high-resolution
  pictures never see it; `frame_N_out.bmp` (with `ILLBLEED_OUTPUT_SIZE`) and
  the overlay test's menu frames show it, as presented. ini keys `gamma`
  (`ILLBLEED_GAMMA`) and `stick_camera_sensitivity`
  (`ILLBLEED_STICK_CAMERA_SENSITIVITY`; the old `freecam_speed` is still
  read). `test_gpu --present` (ctest `test_gpu_present`) checks the shader
  against the table on every value, that a presented frame at 1.00 is
  bit-identical to the path without gamma, and that other values are that
  frame through the table exactly.

## v0.7.22 (2026-12-10)

### Player-facing

- **Map zoom (Enhanced; Settings > Controls > Menus):** on the map, L (LT / LB)
  zooms out and R (RT / RB) zooms in, from a quarter to four times the
  game's scale; both together go back to the game's own scale, and the zoom
  stops there on the way through. The mouse wheel zooms too. It works for
  the map opened with Y and from VISITOR STATUS > MAP. The game draws the
  zoomed map itself (its own scale value, put back as the map closes), so
  the explored area, the scrolling limits and the player marker stay as the
  game makes them. Off in Original, where L / R do nothing on the map, as on
  the Dreamcast.
- **Fixed: the right-stick camera, always-run and the first-person invert
  did nothing in some areas** (v0.7.21 play-test: attraction 5's corridor
  HM08A). The test for "the player is walking freely" also asked for a
  game value that only some areas set. In fights the right-stick camera
  stays off on purpose: the game's own fight camera takes over there.
- **No more hitches while other programs keep the PC busy:** with a browser
  using most of the CPU, the game could stop for a fraction of a second (a
  69-ms stutter in the v0.7.21 play-test) because every pad check asked the
  console window's process a question and waited for its answer. It is now
  asked once at start-up. The game also no longer waits for its own helper
  threads when they are held up: the picture hand-over to the presenter, the
  menu overlay, the disc thread and the log are all hand-offs it never waits
  on (at worst one picture or one overlay update is skipped).

### Development

- The prerelease stage `hm08a` (`--hm08a-state`, default
  `testdata/hm08a_freecam.ilbstate`) checks the free camera and always-run
  in HM08A.
- **Stall watch names the whole stack:** `[stallwatch]` lines now unwind the
  emulation thread's stack properly (a copy taken while it is suspended,
  unwound with the modules' unwind tables) and name every frame:
  `ntdll!NtDeviceIoControlFile+0x17 < KERNELBASE!GetConsoleWindow+0x2f <
  illbleed!...`, the exe's own functions by name in the llvm-mingw build.
  v0.7.21's fixed 8-KiB stack read failed near the end of a stack and named
  nothing past ntdll. `ILLBLEED_STALLWATCH_MS` sets the threshold (tests: 20).
  New test `test_stallwatch`. Findings, and the list of every blocking call
  the emulation thread can make with its status, in timing.md.
- `runtime/src/mapzoom.c`, unit-tested in `runtime/tests/test_mapzoom.c`;
  the prerelease stage `mapzoom` zooms, closes, saves and loads a zoomed
  state and checks the option off writes nothing. Input scripts take
  `wheel=<notches>`.

## v0.7.21 (2026-12-09)

### Player-facing

- **A slow drive no longer freezes the game:** the game data is now read on
  a thread of its own. If the drive answers late (the 0.2-0.3 s "disc"
  freezes of the v0.7.19 play-test, on a busy system drive), the game's
  disc drive simply stays busy a little longer, as a real GD-ROM does while
  it seeks, and the game keeps running: a load takes that much longer
  instead of the picture and sound stopping. Tested with every read made
  300 ms late: no frame held up by the disc. Headless and scripted test runs
  keep reading synchronously, so their results stay exactly reproducible
  (`ILLBLEED_DISC_ASYNC=0/1` overrides).

- **New assist: Max money (Settings > Accessibility & Assists):** your money
  stays at $99,999,999, the most the game itself allows (and shows whole, in
  the shop and on VISITOR STATUS), so Bloody Mary's drug store sells you
  anything. Off in both Original and Enhanced, and in settings from an
  earlier version; `cheat_money` / `ILLBLEED_CHEAT_MONEY`. Like the other
  assists it is marked "changes gameplay", listed in bug reports, and
  switching it off leaves the money where it is (also in the game's own
  save).
- **A damaged part of the installed game data is shown in the window:** if
  a part of `illbleed.sbd` fails its checksum when the game first reads it,
  the window now says so and how to repair it (run setup again with your
  disc image); before, only `log.txt` did. A read error (a drive that was
  disconnected or is failing) is worded apart from damage, since nothing is
  wrong with the data and the next read tries again. The message box at
  start-up no longer says "disc image not found" when it is the installed
  game data that cannot be used.
- **Repairing the game data no longer rebuilds the game:** when the game is
  already built and only `illbleed.sbd` is missing or damaged, setup now
  writes it again from your disc image, checks the game on it and stops: no
  compiler download, no translation, no compile. The repair needs the disc
  image (the README says so now); without it setup says so and asks for it.
- **Setup when only the image's sheet is left:** the README allows deleting
  the image once the game data is installed; if the `.gdi` or `.cue` is still
  there but its track files are not, setup now uses the installed game data,
  as it already did when the whole image was gone, instead of refusing.
- **Rumble after a controller reconnects, and at exit:** after the pad was
  unplugged and plugged in again, the next rumble at the same strength as
  the last one was not sent; now it is. Quitting while the motors were
  changing could leave them running; they are now always stopped last.

### Under the hood

- The installed game data's header must have the format's own chunk size,
  and no track may end past the last frame address; a crafted file with
  matching checksums could otherwise make the installer read past its
  checksum table (review 4 A-4).
- Setup no longer reuses an `illbleed.sbd` it has no record of (no SHA-256
  in `build.json`, for example one copied in from elsewhere): it writes it
  again from the image, which it has checked against the original disc's
  files. Clearing the build cache now only touches a `work\` folder that
  setup created (it marks it, `.stillbleed-work`; a `work\` left by an older
  setup is recognised by its files); one of someone else's is left whole.
  `rm_rf` given a junction removes only the link (review 4 A-7 and nits).
- `tests/setup/test_setup_flow.py` (ctest `test_setup_flow`): setup's
  repair, "Already built", sheet-without-track and unrecorded-data paths
  on a synthetic disc image, with a stand-in for the built game
  (`test_setup_fakegame`); no game data, compiler or network.
- The compiler download is described as 86 MB everywhere (it is 85.8 MB).
- `STILLBLEED.exe --headless` redacts its output like setup's (the profile
  folder as `%USERPROFILE%`).
- Release gate (`tools/gate.py`): refuses installed game data (`.sbd`) as
  its disc, given or from `disc_image.txt`, so its install always reads a
  `.gdi`, `.cue` or `.chd` through setup (A-7); removes each worktree
  junction on its own and always prints the cleanup hint (A-9); writes
  `gate-record.json` and `SHA256SUMS.txt` before it renames the candidate
  (A-9). `tests/gate/test_gate.py` (ctest `test_gate`) covers these.
- `tools/make_release.py`: passes the commit to the build
  (`-DSTILLBLEED_COMMIT`), so the version line no longer depends on git
  being on the release build's reduced PATH, and fails if the reference
  exe does not hold it (A-8); refuses a release folder with
  `gate-record.json`, or a file it did not write, before building anything
  (A-9).
- Disc reads no longer make four system calls each for the `[disc]` line's
  thread times and page faults: none with the line off
  (`ILLBLEED_DISC_SLOW_MS=-1`), two per interval with reads at the default
  threshold (more only in an interval whose reads reach it, which then
  reports them from its first read to its last), and around each read only
  with `ILLBLEED_DISC_SLOW_MS=0` (review 4 B-6).
- The last few milliseconds of each frame's pacing wait are a plain spin:
  `SwitchToThread` there could give the core away for a whole time slice
  on a busy PC and wake the game late. In A/B runs the worst late wake-up
  was 0.57 ms spinning against up to 13 ms before (review 4 B-7).
- The interpreter's 64K-entry decoder is built at start-up (about 10 ms)
  instead of at the first interpreted function, which happened in the
  middle of play on the emulation thread (review 4 B-7).

- Two functions of the drug store's menu (0x8C027A8C, 0x8C027B0C) ran in the
  interpreter; they are now translated like the rest of the game.
- `tools/prerelease_check.py` stage `shop` (from
  `testdata/attraction4_cleared.ilbstate`, or `--shop-state`): walks to the
  drug store and buys a HASSY; with Max money on the money is $99,999,999
  before and after, with it off it drops by the $350 price.
- **Long hitches say what the game's thread was waiting on:** when one
  frame's work runs 50 ms or more, a `[stallwatch]` log line records what
  the thread was doing meanwhile: running, waiting for a CPU, waiting on a
  page fault, a lock or I/O, where in the code it was, the process's hard
  page faults and the busiest other programs (`ILLBLEED_STALL_WATCH_MS`, 0
  off). The 5-second statistics line now has the working set and page
  faults too. The 0.1-0.3 s freezes of a v0.7.19 play session had the
  thread off the CPU, and nothing said why.
- **The log can no longer hold up the game:** writing the log to disk could
  make any log line of the game wait for the disk (when the log is a file
  opened write-through, as with `tools/play.ps1`). Two of the freezes of
  the v0.7.19 session came right after a statistics line, the longest
  (0.28 s) among them. The log now always goes through a 1 MiB pipe that a
  thread of its own writes to the file; nothing is lost at exit, on a crash
  or on Ctrl+C. The statistics lines also have their own share of the frame
  time, and the overlay's controller reads are no longer counted twice.

## v0.7.20 (2026-12-09)

### Player-facing

- **Opening the map no longer squeezes the picture in widescreen:** the game
  switches to the map about 20 frames before it stops drawing the world, and
  v0.7.19's map fix drew those fading frames as flat screen graphics, so the
  world shrank into the 4:3 centre. Now only frames with no 3D scenery are
  drawn that way; the map itself is unchanged and still whole.

- **Quick saves are an option (Settings > Saves):** "Quick saves (F5 / F9):
  save and load anywhere", `quick_saves` / `ILLBLEED_QUICK_SAVES`. On in
  Enhanced; off in Original, where you save only where the game lets you, as
  on the Dreamcast. With it off, F5, F9, Shift+F9 and the developer save
  slots only show "Quick saves are off (Settings > Saves)". Custom settings
  from an earlier version (an `illbleed.ini` without the key) keep quick
  saves on. The game's own saves and the save state in a bug report (F12)
  are not affected.
- **One-hit kills: the doll in attraction 4 dies in one hit.** Its first
  hit only woke it up, so it took three hits with the assist on. Nothing
  changes with the assist off.

### Under the hood

- Input scripts: `savestate quick`, `loadstate quick` and `loadstate
  quick-backup` stand for the keys and follow the option; items with a file,
  and `ILLBLEED_SAVESTATE` / `ILLBLEED_LOADSTATE`, are developer tools and
  always work. `savestate_roundtrip` (ctest) and the prerelease `quicksave`
  stage check the off path: the message, no file, no load.
- **Slow disc reads say which part was slow:** an interval whose disc reads
  took 20 ms or more gets a `[disc]` log line: the slowest read, the
  installed data's first-read checks, the file reads, the copy, and how much
  of it the game's thread spent in the kernel or its own code, with the page
  faults (`ILLBLEED_DISC_SLOW_MS`). A 236-ms hitch in a v0.7.18 play session
  was charged to the disc with nothing finer to go on.

## v0.7.19 (2026-12-09)

### Player-facing

- **The in-game map no longer slides apart in widescreen:** the red explored
  areas were drawn half as screen graphics and half as scenery, so their
  bands moved against the floor when the map was scrolled. The map is now
  drawn whole; 4:3 and the game itself are unchanged.
- **Faster, steadier disc reads:** fast loading reads the disc in runs of up
  to 64 sectors, and the installed game data's check runs about 4x faster;
  disc time on the boot route fell from about 0.2 s to 0.05 s.
- **The controller is read off the game's thread:** a slow answer from the
  controller driver can no longer hold up a frame. Rumble writes go the same
  way.

- **Bumpers jump between item list headings (Enhanced):** in VISITOR
  STATUS > ITEM LIST, LB / RB (L / R, also LT / RT and the R / V keys) go
  straight to the previous / next heading: RECOVERY, THE OTHERS, DOCUMENTS,
  wrapping round. The game's own Left / Right does the move (its sound,
  scrolling and descriptions), so it takes about a tenth of a second. Settings
  > Controls > Menus, `menu_heading_jump`; off in Original, where L / R do
  nothing in that list as on the Dreamcast.

### Under the hood

- **Slow frames name their cause:** the `[spg]` and `[stall]` lines break a
  slow field into render, disc, sound, controller and the rest, and say how
  much of the time the game's thread actually ran (so host load shows).

## v0.7.18 (2026-12-09)

### Player-facing

- **Third review, runtime:** a display change that reverts keeps the setting
  you had chosen; F9 pressed while a quick save is still being written is
  cancelled if that save fails; Ctrl+C or closing the console cannot hang the
  exit; a crafted save state that would crash the renderer is refused; audio
  drop-outs on the release route fail the check even on a busy machine.
- **Install the game data (new default):** setup writes a sector-exact copy
  of your disc into `game\data\illbleed.sbd` (about 1.2 GB, checked against
  its SHA-256 before use), and the game no longer needs your disc image. Pick
  "Keep using my disc image where it is" (`--disc-in-place`) to skip it.
  A reinstall or update reuses game data that still verifies.
- **Free the build cache:** at the end of an install, setup offers to delete
  its build cache (about 435 MB: the compiler and the intermediate files).
  The default is to keep it; a later update without it downloads the
  compiler again (86 MB) and takes about a minute longer. `--clear-cache` /
  `--keep-cache` answer without asking.
- **A missing disc says how to fix it:** when the game cannot find its disc
  image or game data, it names what it looked for and says to run
  `STILLBLEED.exe --setup` (a message box when windowed).
- **Setup's own error lines and its previous log** hide your user folder like
  its log does (a launcher may capture them).

### Under the hood

- **Release tooling (third review):** the release zip gets its name only from
  a passed gate, which also records the commit and the zip's SHA-256 and
  checks the real compiler download; the unit tests also run on the shipped
  compiler; `gate.py --cleanup` removes a gate's worktree safely.
- The guest's floating-point mode is also checked after the game's entry
  hooks and the safe point; save-state loads check the renderer's per-strip
  fields, user clip and volume cull mode, with crafted-section tests.
- The setup's cache clean-up deletes only its own entries, never follows a
  junction and refuses system and profile folders (`test_setup_cache`); the
  game data's reader is checked sector by sector against the disc image
  (`test_discdata`).

## v0.7.17 (2026-12-09)

Fixes from the second code review.

### Player-facing

- **Settings are kept when you quit with Settings open:** closing the
  window (Alt+F4, the X) or the console while Settings is open saves what you
  changed, as closing Settings does. A display change still waiting for Keep
  is not saved.
- **A preset you pick is saved as picked,** also when an `ILLBLEED_*`
  variable set the same value for that run (Original picked under
  `ILLBLEED_FREECAM=0` with an Enhanced ini was saved as Custom).
- **Screen saver and sleep:** the game keeps the display and the PC awake
  only while you play; paused in Settings, minimised or in the background,
  Windows may turn the screen off as usual.
- **Settings in the background ignores the pad:** after Alt+Tab to another
  program, the pad no longer changes options or closes Settings behind it.
- **The Fullscreen checkbox** ends a display change waiting for Keep (as
  Alt+Enter does), so the timer cannot undo the toggle 15 s later.
- **Windows' own keys are not game keys:** Alt+Tab, Win+Tab, Ctrl+Esc and
  Alt+Esc no longer press Map or Start on the way out, and a mouse button
  held as a menu closes waits for its release.
- **Opening Settings as a movie starts** pauses at once (it could run on for
  a third of a second behind the menu).
- **F5 then F9 with a save that failed:** the load is cancelled and the
  message says so, instead of loading the older quick save.
- **Ctrl+C or closing the console window** ends the game through its normal
  exit: settings, the desktop display mode, the log's last lines and the
  console's text selection are all put back.
- **Smooth distant textures:** see-through cut-outs (fences, grilles,
  foliage) keep their full shape at a distance.
- **One-hit kills:** an enemy that takes over another's object no longer
  inherits its "armed" state.
- **Bug reports and setup.log:** more forms of the user name are hidden
  (`HOME=/home/<name>`, `/Users/<name>`, `-I` and `KEY=` glued paths), and a
  cut log never starts in the middle of a path. Setup's raw compiler output
  is kept in its cache work folder, not beside `setup.log`.
- **Save states:** a damaged or crafted state with an out-of-range YUV
  converter index, an open polygon strip with no list, a bad AICA envelope
  phase or timer step, or a wrong scheduler event count is refused instead
  of loaded.
- **Setup:** refuses a disc with a file listed twice or extra files, bounds
  the disc's directory walk more tightly, drops more compiler-related
  variables from its environment, and never takes the compiler download from
  the browser cache.

### Under the hood

- **Release tooling (developers):** `tools/gate.py` runs the whole release
  gate in one command (a skipped test is a failure); make_release requires
  the tag, gates the Fast setup variant, scans the linked exe, names ungated
  packages `-UNGATED` and can verify the uploaded toolchain URL;
  prerelease_check turns checks that could not run, and route underruns
  above the recorded baseline, into failures in `--release`.
- Assists check every pointer they read from the game for its whole access
  and the end of RAM; the guest's floating-point mode is checked after each
  run of the scheduler's events, not only at the next poll.
- One definition of "headless" for every module (`ILLBLEED_WINDOW="0 "`
  from cmd.exe left host input on); the AICA table test no longer depends on
  one build of the C runtime; `walk-to @<addr>` works without a radius.
- After the "Release v0.7.17" commit, two `gate.py` fixes (ctest's summary
  in both of its forms, UTF-8 output for the non-ASCII install folder) and a
  finding on a stale PGO profile were committed; the tag is on the last of
  them.

## v0.7.16 (2026-12-08)

Fixes and options from the v0.7.15 play-test.

### Player-facing

- **R3 re-centres the camera:** clicking the right stick in does what L does:
  the game turns its camera behind the player and the right-stick camera's
  offset is cleared (the game gets one short L press, only where L re-centres
  the camera). In the first-person free look, R3 (and the keyboard's
  re-centre key) brings the look back to where the view opened. Holding R3 and
  pushing the right stick still moves the camera nearer or farther; Back + R3
  is a chord like any Back + button; R3 mapped to a Dreamcast button under
  Settings > Controls stays that button.
- **No ASSISTS badge on screen:** assists are accessibility options, so
  nothing marks the game screen or screenshots any more. Settings still shows
  "Assists on", and bug reports still record which assists are on.
- **Refresh-rate hint:** when the monitor's refresh rate is not a multiple of
  60 Hz (for example a 75, 144 or 165 Hz desktop), Settings > Display says that
  motion can judder and how to avoid it, and the log notes the refresh rate at
  start-up.
- **README:** the Dreamcast soft reset (hold A+B+X+Y, press Start: back to the
  title screen) is listed under the controls.
- **One-hit kills:** an enemy hit during its attack (the lumberjack, the
  puppets in attraction 3) now dies from that one hit. Before, a hit in the
  armoured part of an attack took its last point of health but did not
  kill it, so it went on fighting until a later hit.
- **No 4:3 flash after a quick load:** after F9 the picture stays the
  widescreen one until the loaded game's first picture, instead of showing
  the 4:3 low-resolution picture for a moment.
- **Smooth distant textures** (Settings > Display, on in the Enhanced
  preset): the many textures the game draws without mipmaps, such as the
  hub's stone stairs and floors, no longer shimmer or crawl at a distance or
  at a slant. Original keeps the game's textures exactly.
- **Entering first person:** the dark shape that sweeps to the left as the
  camera flies into her head is the game's own fade of her model, not a
  rendering error. It is unchanged.

### Under the hood

- Seven game routines that were run by the interpreter in attraction 3 (one
  of them in the boss fight) are now translated.
- **Tests never read your controller:** headless runs (the developer tests)
  no longer read the real pad or keyboard or drive the pad's motors. One
  save-state test failed while the game was being played on the same PC,
  because after its scripted route it read the player's controller.
- Input scripts: `walk-to @<addr>` walks up to a moving object (an enemy);
  `ILLBLEED_ENEMY_LOG` logs the tracked enemies; new pre-release checks for
  R3, the load hold and the armoured hit.
- README credits: what was ported from the DCRecomp projects, and the C
  route STILLBLEED took.

## v0.7.15 (2026-12-08)

Fixes from the v0.7.14 play-test.

### Player-facing

- **Fixed a hitch every 5 seconds** in the player build (installed by
  setup): the game's log was written one character at a time, which cost
  about 50 ms per status line. The log is now buffered and written every
  100 ms.
- **Controller Back button:** Settings opens as Back is pressed, not on its
  release. Pressing another button or trigger while Back is held (a chord)
  closes Settings again at once, changes nothing, and the other button reaches
  the game. Back + L five times still toggles developer mode (L never reaches
  the game). Back or B closes Settings.
- **Paused picture:** after a quick load (F9) or quick save (F5) while
  Settings is open, the picture under the menu stays the widescreen
  high-resolution one instead of a 4:3 picture with the HUD cut off.
- **Display changes:** closing Settings now keeps a display change; it is only
  reverted after 15 seconds while the "Keep this display setting?" question
  (now above every Settings page) is still on screen, or at once with Revert.
  A revert also restores the fullscreen type. The Display page shows the mode,
  resolution and refresh rate actually on screen, warns when that is not the
  chosen mode, and says when a change was reverted.
- **Quick saves:** F5 shows "Quick saved" with the time, F9 "Quick save
  loaded" (briefly, also over the paused Settings screen).
- **Left mouse button:** examines, takes and talks (A) while exploring and
  attacks (X) in a fight (new "Action or attack" binding, `key_context`); F
  stays attack. An `illbleed.ini` with the old default (`key_attack = Mouse1, F`)
  gets the new layout; your own bindings are kept.

### Under the hood

- The release checks now include a steady-play frame-time check that fails
  on a periodic hitch like the 5-second one, with the game's error output
  sent where `tools/play.ps1` sends it; new pre-release stages for the
  display-change question and the left-click binding.

## v0.7.14 (2026-12-08)

Fixes from the second code review.

### Player-facing

- **Menus and input:** buttons and keys held as Settings closes (including the
  keyboard's Space) no longer reach the game until released; holding F1 or
  Esc no longer flickers the menu open and shut; Alt+F4 works with a menu
  open; a controller unplugged while Back is held no longer opens Settings
  later; the right stick no longer turns the camera under the developer menu
  or the first-launch question; F1, F5, F9 and F12 are refused as key bindings in
  `illbleed.ini` too, and trying F9 as a binding no longer loads the quick
  save; absolute-mode mice (remote desktop, tablets) turn the camera.
- **Window:** the display no longer goes to sleep during pad-only play; the
  IME (Japanese/Chinese input) is off for the game window; Alt and F10 no
  longer open the system menu loop; Alt+Enter cancels a pending "keep this
  display mode?" revert.
- **Folders and user names in any language:** the game and the installer
  declare the UTF-8 code page, so folders and user names outside Windows'
  ANSI code page work.
- **Settings file:** values set through `ILLBLEED_*` variables are no longer
  written into `illbleed.ini`.
- **Save states:** damaged or implausible states are refused before they are
  loaded (format-1 states from v0.5.4 and older no longer load); a quick save
  that cannot be written says so; a load asked for while a save is pending
  waits for it. Load only states you trust (README).
- **Free camera:** reset on a state load.
- **Bug reports:** user names are removed in more forms (names with spaces,
  non-ASCII names, `home` folders); an installed game's report includes the
  installer's `setup.log`.
- **Session log:** a console nobody reads no longer stalls the game.
- **Disc images:** malformed CHD, GDI and CUE files are refused instead of
  overflowing; the boot-file lookup in the disc's root directory is bounded.
- **Installer:** the headless boot check now fails on a crash or a missing
  checkpoint and follows the golden route into gameplay; `setup.log` has your
  user name removed; the cache clean-up deletes only its own object files;
  malformed ISO directories cannot loop; Python runs in UTF-8 mode.

### Under the hood

- **Sound:** the sound filter's tables are built in, so the game's sound
  memory no longer depends on the C runtime's maths library (the same values
  as before). FSQRT uses the SSE square-root instruction for the same reason.
- **Release checks:** `make_release.py` refuses a dirty tree, a README version
  or CHANGELOG heading that does not match, placeholders and private paths in
  any packaged file, and runs the golden and pre-release checks on its
  reference install, which downloads the toolchain from a local server.
  `prerelease_check.py --release` and `golden.py --release` count skips and
  warnings as failures; skipped tests report as skipped in ctest; the
  difftest covers round-to-zero and runs both compilers with the game's
  options.
- **Privacy of the package:** the prebuilt runtime records its PGO profile by
  hash, not by path, and the runtime archives carry no build-machine paths.
- `golden.py`, `perf_check.py` and the PGO training treat a failed or skipped
  run as a failure; route underruns while areas load are reported, not
  warned.
- Developer: `tools/play.ps1` plays the installed player build
  (`build-ship\game`) when it is the newest. The routine release gate is
  now a plain clang-cl build plus the installed package (docs/DEVELOPING.md).

## v0.7.13 (2026-12-08)

### Player-facing

- **Settings on the controller is now Back (View) on its own:** press and
  release Back to open Settings; Back or B closes it. Back+Start is gone (it
  clashed with a Windows controller shortcut), and Back opens nothing if you
  pressed another button with it, so Steam Input and other Back+button
  shortcuts keep working. F1 is unchanged.
- **The game pauses while Settings is open** (in a window): no game time
  passes, the sound fades out and the rumble stops, and play carries on where
  it was. Before, the game kept running with the controller ignored. Buttons
  still held when Settings closes (the B or A that closed it) reach the game
  only after you let go.
- **Developer mode:** the developer menu is hidden by default. Turn it on with
  `developer_menu = 1` in `illbleed.ini`, the `--dev` launch option
  (`ILLBLEED_DEVELOPER_MENU=1` for tests), or on the controller by holding Back
  and pressing L five times within 3 s (again to turn it off; saved, and those
  L presses never reach the game). In developer mode Settings has a Developer
  tab and Shift+F1 opens the developer menu as before; otherwise Shift+F1 says
  how to turn it on. Bug reports note whether it is on. `tools/play.ps1`
  passes `--dev` (`-NoDev` to leave it out).

### Under the hood

- Developer checks: the pre-release check's `padback` stage drives the pad's
  Back through input scripts (new script button `BACK`); unit tests for the
  Back state machine (`test_padcombo`) and the developer-mode precedence.

## v0.7.12 (2026-12-08)

Fixes from two code reviews of everything since v0.7.4.

### Player-facing

- **Key bindings:** a key slot waiting for a key no longer keeps listening
  after you switch section (LB/RB) or menu (Shift+F1); before, every key and
  click (Esc too) was swallowed until the menu closed. It also only listens
  while the game window is in front (keys typed in another program were
  bound), and Esc can be bound to Start again after clearing it.
- **Alt+Enter** no longer also presses Action (Enter's default key).
- **Quick saves:** if a backup cannot be renamed (a file in use), the quick
  save is not replaced and no backup is lost; a failed save puts the previous
  quick save back. Shift+F9 picks the backup after a save still being written
  has finished, so its message names the right one.
- **Bug reports:** the report's save state can no longer be replaced by an F5,
  F9 or Shift+F9 pressed just after F12; the user name is also hidden in
  MSYS/WSL-style paths, in folders outside the user profile (for example
  `D:\<name>\Games`) and in the GitHub link; with two games running, a report
  copies its own session log.
- **One-hit kills:** an enemy that appears in place of a defeated one is armed
  too (it took two hits).
- **First-person free look:** the view no longer jumps after a pause or
  another camera by the mouse movement made meanwhile.
- **Disc image:** with several images in `data`, the game uses the one that is
  Illbleed (USA) instead of the first by name, and lists them if none is;
  `disc_image.txt` is UTF-8 everywhere.
- **More disc image formats:** `.gdi`, `.cue`/`.bin` and `.chd` images are
  read in place (`.chd` through the vendored libchdr); tracks are never
  copied.

### Under the hood

- Installer work in progress (not in a release yet): `stillbleed-setup.exe`
  checks your disc against the release's file list, translates and compiles
  the game with the bundled Python and llvm-mingw, and checks it by a
  headless boot; `STILLBLEED.exe` starts the game or the setup window;
  `tools/make_release.py` builds the release package and refuses
  game-derived content. Notices for CPython and llvm-mingw, and a README
  note on SmartScreen and antivirus for the unsigned release.
- Developer checks: the pre-release check fails on unknown stage names, a run
  with no checks or a missing test_display, checks the emulation speed it
  claimed to, survives a stage's error, and tests the session log's tee;
  input scripts keep no keys held across a state load.
- `docs/HARDWARE.md` and `docs/hardware_measurements.csv`: the real-hardware
  measurements from the four probe discs, with case studies and method.
- CMake gives GCC `-frounding-math` and refuses other non-Clang compilers;
  the pre-release check's player states default to a local, ignored
  `testdata/` folder.

## v0.7.11 (2026-12-08)

### Player-facing

- **Fast loading** (Settings > Gameplay, on in Enhanced): disc reads finish
  almost at once instead of at the GD-ROM drive's speed. Start to first control
  about 16 s -> 8.6 s; attraction 1's loading screen 2.1 s -> 0.1 s; a stage
  load after the character screen 3.2 s -> 1.6 s. The game runs the same code in
  the same order; Original keeps the drive's timing.
- **Sharp HUD** (Settings > Display > HUD and text, on in Enhanced): at higher
  internal resolutions the HUD, text and menus stay crisp instead of blurred,
  and their tiles no longer show seams. The 3D picture is not changed; Original
  keeps the game's filtering.
- **Session log:** the game writes `log.txt` next to its saves (the previous
  session is kept as `log.prev.txt`), so a log exists for every bug report.

### Under the hood

- Pre-release stages for fast loading and the HUD filter; the log is teed so
  the file and the console get the same bytes.

## v0.7.10 (2026-12-08)

### Player-facing

- **Keyboard and mouse:** WASD to move (Left Shift held: walk, even with
  "Always run on full tilt"; diagonals as fast as straight), mouse look
  (Raw Input, no acceleration; sensitivity and invert under Settings >
  Controls), left mouse button attack, right mouse button first person, E
  action, Q cancel, Tab map, Esc start, R re-centre, arrows for the D-pad. Every
  binding can be changed in Settings > Controls (click a slot, press a key) and
  is saved in `illbleed.ini`. Click in the window to capture the mouse; it is
  let go in the menus, on the pause screen, when you switch windows and on Esc
  in a window. Pad and keyboard work together. The old debug keys (Z X A S,
  IJKL, Q/W) are gone.
- **First-person free look** (Enhanced; Settings > Controls): the first-person
  view (R) turns all the way round and tilts up to 75 degrees, with the mouse
  or the right stick as well as the left stick; the Horror Monitor searches
  where you look. Original keeps the game's 75 / 45 degree limits.
- **Portable folder:** the game runs with no arguments from its own folder and
  keeps saves, settings and the shader cache there; no path from the
  developer's PC is built into the exe any more. The README says where each
  file is.

### Under the hood

- Builds are reproducible (the same sources give the same exe, with no link
  time stamp and no build paths).
- The runtime is a library that holds no game data, and can be installed
  prebuilt; a game build against it compiles only the translated code (the
  same exe, byte for byte). Tests and the PGO build also work with
  llvm-mingw.
- Names taken from the Sonic Adventure 2 decompilation left the repository:
  the translator's seeds are addresses only, and the generated C carries no
  names.
- The generated C is split into files of equal compile cost (67 files, the
  largest 0.55 MB, was up to 2.4 MB), shortening the parallel build.
- Tests: `test_kbm` and a pre-release keyboard-and-mouse stage.

## v0.7.9 (2026-12-08)

### Player-facing

- **Bug reporter:** press **F12** (or Settings > Help > Create bug report) to
  write a report folder and a zip: screenshot, log, system information,
  settings, the last minute of controller input and a frame-time / audio
  summary, with your user name removed from paths. A save state of the moment
  stays in the folder and goes into the zip only if you tick "Include a save
  state". "Open a bug report on GitHub" opens a prefilled issue form (once the
  project's GitHub page exists). Nothing is uploaded by the game.
- The version (from git, at build time) is shown in bug reports.

### Under the hood

- `test_bugreport` (redaction, formatters, PNG, zip, issue link) and a
  pre-release `bugreport` stage.

## v0.7.8 (2026-12-08)

### Player-facing

- **Spot hints as hot / cold:** the heartbeat is now strong and fast only
  near a Horror Monitor spot (about 118 bpm on it) and soft and slow between
  spots (about 65-70 bpm), so it leads you to a spot even where several sit
  close together. Two spots close by add a softer third beat (lub-dub-dub).
  After a trap's own rumble the heartbeat eases back in instead of starting at
  full strength.
- Release documents: MIT licence, completed third-party notices, the
  unofficial-fan-project disclaimer, a player-facing README (developer notes
  moved to `docs/DEVELOPING.md`) and this changelog (v0.5.0 to v0.7.7).

### Under the hood

- The game also builds with the llvm-mingw toolchain as well as clang-cl;
  golden, difftest and the pre-release check pass on that build.
- A pre-release `hints` stage checks the heartbeat's contrast, the third
  beat and the fade back in after a trap.
- Disc images and save states are ignored by git; findings: lessons for the
  next Dreamcast recompilation.

## v0.7.7 (2026-12-08)

### Player-facing

- One-hit kills now also work on regular enemies (experimental): their health is
  set to 1, so the first hit kills.

### Under the hood

- A hook on every enemy's per-frame task finds the enemies; it does nothing
  with the assist off. The pre-release boss stage also checks regular
  enemies.

## v0.7.6 (2026-12-08)

### Player-facing

- New assist: **one-hit kills** for bosses. Any hit that lowers the ENEMY bar
  empties it, and the game's own defeat sequence plays.

### Under the hood

- A pre-release `boss` stage (from players' states) checks that the assist
  fires once on a hit and never on a health rise, a state load or an enemy
  with no health bar.

## v0.7.5 (2026-12-07)

### Player-facing

- Fixed a black screen when re-applying borderless fullscreen (for example when
  picking Enhanced while already borderless).
- **Quick-save backups:** each F5 keeps the previous five quick saves;
  **Shift+F9** loads them, newest first.

### Under the hood

- Eight more game functions, which the v0.7.4 play-test ran in the slower
  interpreter in attractions 1 and 2, are now translated.
- Pre-release stages `display`, `quicksave` and `monitor` (a Horror Monitor
  mark keeps the player free).

## v0.7.4 (2026-12-07)

### Player-facing

- More reliable detection of when the player is walking freely, taken from the
  game's own check (fixes options switching on and off in one area).
- Controller rumble stops when a save state is loaded.
- New assist: **No bleeding**.

### Under the hood

- The old test read a word that turned out to be the music's status, not
  control; the pre-release check now asserts the player-free rule in every
  stage and gains a stage with pauses and a trap's rumble.

## v0.7.3 (2026-12-07)

### Player-facing

- Exclusive fullscreen now only leaves when another program takes the focus.
- Fixed parts of stages popping in at the edges at 16:9 (the game's own view
  cull is widened to match).
- Fewer audio drop-outs.
- F5 and F9 ignore key auto-repeat.

### Under the hood

- 20 functions that the v0.7.2 play-test ran in the interpreter are now
  translated; `pgo_build.py --jobs`.

## v0.7.2 (2026-12-07)

### Player-facing

- **Spot hints (Subtle):** a soft heartbeat in the controller near places where
  the Horror Monitor can still be used. Spot-hint strength 0 is silent.

## v0.7.1 (2026-12-07)

### Player-facing

- **Settings screen** for players (F1 or Back+Start) with the **Original**,
  **Enhanced** and **Custom** modes; the game asks once at first start.
- Enhanced turns the first-person up/down look the other way round from the
  game's own (inverted) look; the Controls page shows the box in player
  terms.
- An ASSISTS badge replaces the MODIFIED one; "Spot hints" replaces the trap
  rumble option (the old setting is still read).
- Developer tools moved to their own menu on **Shift+F1**.

### Under the hood

- `test_settings`: presets, migration of older settings files, the
  first-launch question.

## v0.7.0 (2026-12-07)

### Player-facing

- **Display modes:** windowed, borderless and exclusive fullscreen (including
  NVIDIA DSR / AMD VSR resolutions), Alt+Enter.
- Automatic internal resolution that fits your screen.
- Anti-aliasing: MSAA 2x/4x/8x and 2x supersampling.
- VSync can be switched in the menu; the window is sized for the monitor's
  DPI.
- The window is now titled STILLBLEED.

### Under the hood

- `test_display` drives the display-mode logic with fake operations; a
  headless run never changes the display mode or shows a window (ctest
  `headless_no_window`).

## v0.6.3 (2026-12-07)

### Player-facing

- Faster: the translated game code needs about 20% less CPU time, with the
  game's behaviour unchanged.

### Under the hood

- Store-queue stores are inlined in the translated code, and the library's
  unsigned division chains are fused into one host divide; the built-in
  sampler can attribute time to single guest instructions.

## v0.6.2 (2026-12-07)

### Player-facing

- Faster sound: the game's sound-CPU driver is translated ahead of time, cutting
  the sound emulation's CPU time by about 40%.

### Under the hood

- Probe disc 4 on a real Dreamcast: the effect DSP, SH-4 memory and MMIO
  timing, ARM7 timing, DMA and the TA's input.
- The ARM7's cycle costs come from a table; the hardware's measured costs are
  available as an option (`ILLBLEED_ARM_COST=hw`), the default is unchanged.
  The translated driver falls back to the interpreter, and a lockstep check
  compares the two.

## v0.6.1 (2026-12-07)

### Player-facing

- The emulated CPU now runs at 199.49 MHz, the clock measured on a real
  Dreamcast, for more accurate sound and video timing. Save states from
  v0.6.0 still load.

### Under the hood

- `tools/play.ps1` plays the PGO + ThinLTO build by default; the SH-4's
  performance counters count cycles; the golden hashes are re-recorded for
  the new clock.

## v0.6.0 (2026-12-07)

### Player-facing

- Performance pass: smoother frame pacing and less CPU time per frame. The
  GPU's render is no longer waited for inside the game's frame (emulation
  work per frame in the graveyard 14.4 -> 8.7 ms).
- Optional frame-time graph.
- Steadier frames on a quiet PC: the pacing stays awake for the last 4 ms of
  each wait, so the CPU does not clock down (`pace_spin`).

### Under the hood

- Per-frame host records, a frame-time summary at exit, a built-in sampling
  profiler and `tools/perf_check.py` for steady-play timing; a pre-release
  `loaded` stage.
- Fast paths for store-queue and VRAM accesses; the native scan-out and
  framebuffer hash are skipped while the displayed picture is untouched.
- Optional PGO + ThinLTO build (`tools/pgo_build.py`).

## v0.5.5 (2026-12-07)

### Player-facing

- Save states made with one build now load in later builds (when the game code
  they need is unchanged), and an incompatible state is refused safely instead
  of crashing.

### Under the hood

- Save-state format 2; `savestate_roundtrip.py --load-exe` checks that
  another build continues a state with identical guest hashes.

## v0.5.4 (2026-12-07)

### Player-facing

- Floating-point maths now matches the Dreamcast's hardware bit for bit
  (verified with test discs on a real console). Save states from earlier
  versions do not load.

### Under the hood

- Probe disc 3 ran a published bit-exact model of the SH-4's FPU
  (sh4_fpu_approx, MIT, vendored) against the real console: 14 of 16 tests
  passed, and the one rule they found (tiny results with DN=1) is built in.
- The model runs as a closed form in SSE2/AVX2, proved equal to the model by
  `tools/fpu_verify` (all FSRRA inputs, 100 M FIPR/FTRV cases per mode).

## v0.5.3 (2026-12-06)

### Player-facing

- Cheats refill the current life and adrenaline gauges. Infinite adrenaline
  and invincibility now act (the gauges' maximum and current values were
  read the wrong way round, so nothing was written).

### Under the hood

- Input scripts can poke memory; the pre-release check covers the cheats on
  and off.

## v0.5.2 (2026-12-06)

### Player-facing

- Fixed the controller not responding after closing the menu with its Close
  button.
- Fixed shadow glitches when a shadow reaches behind the camera.

### Under the hood

- Headless menu clicks for tests; the pre-release check switches an option
  through the menu and checks that the player still moves.

## v0.5.1 (2026-12-06)

### Player-facing

- Options now work in the starting area and the graveyard, not only in the main
  park.
- Widescreen fixes for the intro skip screens; with the video output off the
  window shows black instead of the last picture.
- Sound closer to the hardware: the AICA's envelopes (the game's notes were
  up to 2.8x too slow) and the effect send's gain, from probe disc 2.
- Fewer audio drop-outs after loading a save state, and more precise frame
  pacing.
- The FPU's FMAC, FSRRA, FIPR and FTRV follow probe disc 2's hardware
  results. Save states from v0.5.0 do not load.

### Under the hood

- Probe disc 2 results recorded: clocks, FPU rounding, AICA envelope and DSP.
- Input scripts: a wait holds every later item, `walk-to` steers to a point,
  a failed script ends a headless run; a per-frame status log for tests.
- `tools/prerelease_check.py`: one headless pass/fail check over intro skips,
  a graveyard route, the options, attraction 1 and steady play.

## v0.5.0 (2026-12-06): first playable beta

### Player-facing

- The park, the graveyard tutorial and the first attraction can be played.
- In-game menu, free camera, cheats, save states, widescreen.
- Camera invert options, "Full tilt always runs", the Horror Monitor always
  held, and a trap-proximity pulse on the Jump Pack; all off by default.
- The game runs at a raised priority by default, so it keeps its speed while
  other programs are busy.
- Fixes for render stalls and audio output.

### Under the hood

- Checks behind the release: the Flycast comparison oracle, golden hashes of
  the guest state along a scripted route, shadow checks against the
  interpreter, a save-state round trip and timing probe discs on a real
  Dreamcast.

## Before v0.5.0 (2026-12-05 to 2026-12-06)

Development of the recompiler and runtime: SH-4 to C translation, the Dreamcast
hardware runtime (interrupts, timers, GD-ROM, controllers and memory card),
sound and graphics, the Vulkan renderer, widescreen without stretching, the
Flycast comparison oracle, scripted input, save states, and timing measurements
on a real Dreamcast.

- **Extraction and the translator (12-05):** a GD-ROM extractor; Katana SDK
  functions named by signature matching; an SH-4 decoder, function discovery
  and C emitter that translates every function found (4,327 at first, 5,584
  once a pointer finder added the ones reached only through pointers) into C
  that compiles with clang-cl; a differential tester against an independent
  SH-4 interpreter.
- **The runtime and first boot (12-05):** SH-4 helpers, memory and MMIO, the
  event scheduler, interrupt controllers, timers, display timing, DMA, the
  BIOS and GD-ROM emulated at a high level, controller, memory card and Jump
  Pack. The recompiled game boots to its sound initialisation.
- **Audio (12-06):** an ARM7 interpreter runs the game's sound driver, with
  the AICA, a 64-voice mixer and WASAPI output; then the effect DSP, the
  manual's envelope key scaling and filter cutoff, and saturation like the
  hardware.
- **Graphics (12-06):** a TA decoder and software rasteriser, then a Vulkan
  renderer at a multiple of the native resolution with the software backend
  as reference, per-pixel translucency sorting, modifier volumes, and
  widescreen that never stretches a 2D image.
- **First picture to title screen (12-06):** fibers for the game's stack
  switches and an interpreter fallback for code without a translation; the
  fix for functions whose code starts below their entry let the logo movie,
  the intro and the title screen play.
- **Verification (12-06):** the Flycast oracle (its first findings fixed the
  boot FPSCR and interrupts that never moved to their stack), scripted input
  with a fixed clock for reproducible runs, golden hashes, shadow checks and
  save states; the first timing probe disc ran on a real Dreamcast.
- **First gameplay (12-06):** a scripted route reaches player control, then
  attraction 1; the first play session's fixes (story name cards at 16:9,
  audio drop-outs, a pop on loading a state); render stalls cut with a
  pipeline cache and faster texture decoding; the overlay menu with its
  options and cheats.
- Parts of the audio, renderer and translucency code are ported from the
  MIT-licensed IllbleedRecomp and BlueStingerRecomp (THIRD_PARTY_NOTICES.md).
