# Changelog

STILLBLEED's releases, newest first. Version numbers are the git tags.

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
- **No console window beside the game when RecompLauncher starts it.** The launcher (and double-clicking game\illbleed.exe) opened a console window next to the game, and closing it ended the game. The game now closes a console window that was made for it alone. Run from a terminal, it still shows its log there; STILLBLEED.exe and the shortcuts never opened one.

## v1.0.1 (2026-12-13)

### Fixes
- **Setup failed for most players** with "the built game does not behave like the reference build", even though their game had built correctly. The game's virtual memory card used the PC's local time, while the console's own clock uses UTC; a fresh card's date therefore depended on your time zone, the game reads it while booting, and setup's start-up check only passed in one time zone. The memory card now uses UTC like the console clock, so the game behaves the same everywhere. Thanks to the players who sent their setup logs through RecompLauncher.

### Tests
- The memory card's date is checked byte for byte in four time zones, and the whole-game golden route also runs in three other time zones.

### Documentation
- README: the disclaimer's bold text no longer breaks across a line, which some sites (RecompLauncher) showed as literal asterisks.
## v1.0.0 (2026-12-11)

The first public release. *Illbleed* (USA) runs natively on Windows, built on
your PC from your own disc. Played through to the true ending on this build.

### The game
- The whole game: the park, all six attractions, the endings, the bonus
  minigame, memory-card saves (up to four cards) and the game's own options.
- Timing, sound and floating-point maths taken from a real Dreamcast, so sound
  and picture stay in step and the game behaves as on the console.

### Picture
- Widescreen (Auto, 16:10, 16:9, 21:9, 32:9) that widens the 3D view; menus,
  the HUD and the videos keep their 4:3 shape in the centre.
- Internal resolution up to 8x, MSAA and SSAA, texture filtering, sharp HUD and
  text at high resolutions, borderless or exclusive fullscreen (including NVIDIA
  DSR / AMD VSR resolutions), VSync, and a brightness calibration.

### Play
- **Original** (as on the Dreamcast) and **Enhanced** modes, with every option
  also adjustable on its own.
- A right-stick camera, invert options for third and first person, always run at
  full tilt, map zoom, item-list shortcuts, button remapping and rumble strength.
- Keyboard and mouse controls (rebindable), with the mouse captured in
  fullscreen. A controller is recommended.
- Fast loading, quick saves anywhere (F5 / F9), and **Title screen** in
  Settings to return to the game's title.
- Spot hints: an optional soft heartbeat in the controller near places where the
  Horror Monitor can still be used.
- Assists, all optional and marked as changing gameplay: invincibility, no
  bleeding, one-hit kills, infinite adrenaline, pulse limit, free Horror Monitor
  use and max money.

### Setup and support
- Setup builds the game from your own disc image, then checks that the result
  matches the official build exactly. No game data is included.
- Installs per user, without administrator rights (default
  `%LOCALAPPDATA%\Programs\STILLBLEED`, or a folder you choose), with optional
  Start menu and desktop shortcuts, or as a portable folder with nothing
  registered. Setup follows Windows' light or dark mode.
- Uninstall from Settings > Apps > Installed apps; it asks before deleting your
  saves and settings (kept by default). A newer release updates the installed
  copy and keeps them.
- Settings, saves and logs stay in the install folder.
- An update check (manual, with an optional daily check) and a bug reporter
  (F12) that saves a report you can attach to an issue.

See the [README](README.md) for system requirements, installation, controls and
the [Test notes](README.md#test-notes).
