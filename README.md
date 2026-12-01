<p align="center"><img src="systems/stub/art/station-logo.png" width="200" alt="StubStation logo"></p>

# StubStation-PS5

> ## ⚠️ THIS IS NOT AN EMULATOR
>
> StubStation plays **no games**: only its own test games, made to test your console, your TV and the interface.
> To play Saturn, PC Engine, Mega Drive / Sega CD / 32X or Super Nintendo games, use YmirStation, TurboStation,
> MegaStation or CycleStation.

**A test app for jailbroken PS5**, by JJBurtenshaw. It is the interface of YmirStation, TurboStation, MegaStation and
CycleStation with a small built-in test core where their emulator would be. Everything around the emulator works as in
those apps (the shelf, starting a game, the game menu, save states, saves, settings, NFS shares, scraped art), so it is
the place to:

- **check your setup**: whether your TV's VRR follows a game's own frame rate, whether 120 Hz works, your controllers,
  sound, an NFS share or a library of scraped art, before an emulator is involved;
- **read about what all the apps share**, in [`docs/FEATURES.md`](docs/FEATURES.md).

A notice says so each time StubStation starts; Settings > About > Startup notice turns it off.

The interface is [SwanStationPS5](https://github.com/darkxex/SwanStationPS5)'s, by AngelXex.

## The test games

They come in the release zip, in its `test-games` folder (and are in
[`systems/stub/test-games/`](systems/stub/test-games/) here): copy the whole folder's files (the `.png` files too: they
are some of the games' covers) to `/data/StubStation/games/`.

| Test game | What it shows | What to look for |
|---|---|---|
| **Frame Pacing** 50, 57.5, 59.94, 60, 60.0988 and 120 Hz | its rate, a bar sweeping at a steady speed, eight boxes lit one a frame | the bar moving without a stutter and every box lit in turn (none skipped, none twice). 57.5 Hz is smooth only with VRR; 120 Hz needs a 120 Hz mode |
| **Test Pattern** (USA, Europe, Japan) | colour bars, every player's buttons, a square moved by the D-pad | each button lights its box; Cross plays a tone; each lands in its region's tab on the shelf |
| **Button Check** | the same, for the controllers | every button of every pad, with Settings > Controls > Multitap for four players |
| **Case tests**: Jewel, Tall, DVD, Snap, 32X Snap, Cardboard Box (USA, Japan) | one of each kind of case on the shelf, and what comes out of it as the game starts | the case's shape and art; a disc spinning out of a jewel case, a cartridge out of a snap case or a box |

Every test game also tests the rest of the app: Circle adds one to a counter kept in the game's save RAM (the Saves
screen lists it), and the game menu's save states keep the square where it was.

### Frame pacing

Each game's frames are shown when its own clock says, the TV following with VRR: the Frame Pacing games show whether
it does. How it works: [`docs/FEATURES.md`](docs/FEATURES.md).

## What the apps share

The features every app has (NFS shares, zipped games and BIOS packs, scraped art from RetroPie, ES-DE or RetroArch) are
described in [`docs/FEATURES.md`](docs/FEATURES.md), the page each app's README links to.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts StubStation on the
  home screen from `/data/homebrew/PPSA98644/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.

No BIOS and no games: the test core needs neither.

## Getting started

1. **Download** `StubStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and extract it: it
   holds the `PPSA98644` folder and the `test-games` folder.
2. **Install the app**: copy the `PPSA98644` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories).
3. **Restart ShadowMountPlus** (or the console), and start StubStation once: it creates `/data/StubStation/`.
4. **Copy the test games** (the zip's `test-games` folder's files) to `/data/StubStation/games/`, and restart StubStation, or Settings > Library >
   Rescan library.

### Folders

```text
/data/homebrew/PPSA98644/     the app
/data/StubStation/
├── games/                    the test games: .stub files, and covers
├── saves/                    each game's save RAM: <game file's name>.sav
├── states/                   save states
├── covers/                   your own cover images
├── logs/                     the session log
└── StubStation.ini           settings
```

## Controls (the test core)

| DualSense | Test core |
|---|---|
| D-pad | moves the square |
| Cross | a tone, higher with the square higher |
| Circle | adds one to the save counter (in the save RAM) |
| every button | lights its box, for each player |

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake
git clone <this repository> StubStation && cd StubStation
git submodule update --init --recursive third_party/rcheevos
git submodule update --init third_party/swanstation      # its libretro headers
SYSTEM=stub make                                         # -> dist/PPSA98644/, its zip, and StubStation-PS5-v<version>.zip
```

No emulator is downloaded: the test core is part of the app. `tools/make-stub-test-games.py` makes the test games.

The same repository is the source of every Station app: YmirStation, TurboStation, MegaStation and CycleStation each
have their folder in `systems/` (`saturn`, `pce`, `md`, `snes`). `tools/station/build.sh` builds all five (or the ones
named), `tools/station/upload.sh` sends them to the PS5 and `tools/station/release.sh` publishes them on GitHub.

## Credits

- **StubStation-PS5**: JJBurtenshaw.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Everything else, with its licence: [`systems/stub/THIRD-PARTY.txt`](systems/stub/THIRD-PARTY.txt).

**Made with AI.** StubStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested on a
PS5 by JJBurtenshaw.

## Legal

StubStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as is
SwanStationPS5. It is not affiliated with Sony. PlayStation and PS5 are trademarks of Sony Interactive Entertainment.
