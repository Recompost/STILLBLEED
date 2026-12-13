# Changelog

STILLBLEED's releases, newest first. Version numbers are the git tags.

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
