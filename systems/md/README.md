<p align="center"><img src="systems/md/art/megastation-logo.png" width="240" alt="MegaStation logo"></p>

# MegaStation-PS5

**A Mega Drive / Genesis, Sega CD / Mega-CD and 32X emulator for jailbroken PS5**, by JJBurtenshaw:
[BlastEm](https://www.retrodev.com/blastem/), Michael Pavone's accurate Mega Drive emulator, with a shelf of 3D game
cases, covers and bezels fetched for you, save states, and games from the PS5's drives, USB or NFS shares.

The interface is [SwanStationPS5](https://github.com/darkxex/SwanStationPS5)'s, by AngelXex.

## Accuracy first

MegaStation is built to play games as the consoles do:

- **Cycle by cycle**: [BlastEm](https://www.retrodev.com/blastem/) emulates the hardware clock cycle by clock cycle,
  with its 68000 and Z80 interpreters (its recompilers, which write x86 code at run time, aren't used).
- **The real BIOS**: Sega CD and 32X games start from your own dumps of the consoles' BIOS, as on the hardware, nothing
  standing in for them.
- **Each game at its own pace**: every frame is shown when the game's own clock says (59.92 frames a second for an
  NTSC game, 49.70 for a PAL one), not rounded to the TV's refresh. On a TV with VRR the TV follows the game, so no
  frame is dropped or shown twice.
- **MegaStation's own fixes to BlastEm**, each found on a game that went wrong (`cores/blastem/patches`):
  - the Sega CD's data transfers keep a word the BIOS acknowledges mid-transfer (*Tomcat Alley* didn't boot without it);
  - the main CPU reading word RAM brings the Sega CD's CPU up to date first, as the BIOS's boot hand-off expects;
  - the 68000's run loop keeps to its cycle budget, and a byte written to memory isn't written twice;
  - CD audio from CHD images starts where the disc's does (their pregaps read as `chdman` stores them).

## What it plays

- **Mega Drive / Genesis cartridges**: `.md`, `.bin`, `.gen`, `.smd`. Each comes in a black snap case, as the games
  did, and a cartridge comes out of it when the game starts.
- **32X cartridges**: `.32x` (or `.bin`). The same snap case, with a 32X cartridge. They need the 32X's BIOS (below).
- **Sega CD / Mega-CD discs**: `.chd`, `.cue` with its tracks, or `.iso`, in a jewel case (a tall one for a tall cover).
  They need the Sega CD's BIOS. Sega CD 32X discs need both. Multi-disc games are one game, discs changed from the game
  menu.
- **Zipped cartridges**: a `.zip` holding one of the cartridge files above plays as it is. (CD games in zips aren't
  supported: use CHD.)

A `.bin` can be a cartridge or a disc: the shelf goes by its size (a disc's image is far larger than any cartridge),
and a game with "32X" in its name or folder is a 32X one; the game is read when it starts. The shelf's tabs sort them:
USA, Europe, Japan, Cart, Disc, 32X, 32X Disc and Multi-disc.

## Also in the app

- **Built for NFS shares**: games play straight from a NAS or PC on your network; a disc is read ahead into the
  console's memory as you play, so a game that jumps across its disc doesn't stutter (Settings > System).
- **Your scraped art**: covers, screenshots, title screens and disc and cartridge scans already scraped with Skraper, Skyscraper,
  ES-DE or RetroArch, beside your games, are used before anything downloaded (Settings > Library > Use scraped art
  beside games).
- **Zipped cartridges and BIOS packs**: a zipped game plays as it is, and a zip in the BIOS folder counts as the files
  in it.

More detail: [`docs/FEATURES.md`](docs/FEATURES.md).

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts MegaStation on the
  home screen from `/data/homebrew/PPSA98645/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **For Sega CD games, a dump of your own Sega CD / Mega-CD BIOS**: one for each region whose games you play (USA,
  Europe, Japan). **For 32X games, the 32X's**: its Master and Slave SH-2 BIOS (2 KB and 1 KB), and its 68000 one
  (256 bytes) if you have it. Any file names: MegaStation knows each BIOS by its contents.

## BIOS files

Put them in `/data/MegaStation/bios/` under any names: MegaStation knows each one by its CRC-32 (the checksums MAME lists),
puts it in for the right region, and shows what it is in Settings > System > BIOS. With several for a region, Left / Right
there chooses; Automatic takes a Sega CD / Mega-CD's before another machine's, the newest first. Mega Drive cartridges
need no BIOS. A `.zip` there counts as the files in it: a BIOS pack can go in as it is, zipped.

| | For | Size | Known dumps (CRC-32) |
|---|---|---|---|
| **Required** for Sega CD games of that region | Sega CD (USA) | 128 KB | Model 2 v2.11X `2E49D72C`, v2.00W `9F6F6276`, v2.00 `8AF65F58`; Model 1 v1.10 `C6D10268` |
| | Mega-CD (Europe) | 128 KB | Mega-CD 2 v2.11X, v2.00W, v2.00; Model 1 v1.00 `529AC15A` |
| | Mega-CD (Japan) | 128 KB | Mega-CD 2 v2.00C; v1.11 `4BE18FF6`; v1.00P `9D2DA8F2`, v1.00C `41AF44C4`, v1.00G, v1.00L, v1.00O, v1.00S |
| Optional | Other machines' (used after a Sega CD's) | 128 KB | Aiwa CSD-GM1, LaserActive, X'EYE `290F8E33`, Wondermega, CDX `D48C44B5`, Multi-Mega `AACB851E` |
| **Required** for 32X games | 32X Master SH-2 BIOS | 2 KB | `DD9C46B8` |
| | 32X Slave SH-2 BIOS | 1 KB | `BFDA1FE5` |
| Optional | 32X 68000 BIOS | 256 bytes | `5C12EAE8` |

The Mega-CD 2 and most Japanese revisions are known by the checksum of their image in the 68000's byte order; one in the
other order is put right. Beware names: in a common BIOS pack, "Mega-CD (J(E)) v1.00s" is the Asian Mega-CD (a PAL
machine; Automatic takes it last for Japan) and "LaserActive v1.05 (JP)" is a Wondermega. A file that isn't a known dump
is still used, after the known ones, by the region its header gives.

## Getting started

1. **Install the app**: copy the `PPSA98645` folder from the release zip to `/data/homebrew/` over FTP, then set its
   permissions to `777` (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories).
2. **Restart ShadowMountPlus** (or the console), and start MegaStation once: it creates `/data/MegaStation/`.
3. **Copy your games** to `/data/MegaStation/games/`, and for Sega CD and 32X games your BIOS to `/data/MegaStation/bios/`.
4. **Start MegaStation** again: the shelf fills, covers arriving as they download.

### Folders

```text
/data/homebrew/PPSA98645/     the app
/data/MegaStation/
├── games/                    the games: cartridges (.md, .bin, .gen, .32x) and Sega CD discs (.chd, .cue)
├── bios/                     your Sega CD and 32X BIOS dumps (any names)
├── saves/                    cartridge saves (<game>.sav) and the Sega CD's backup RAM (scd_U.brm, scd_E.brm, scd_J.brm)
├── states/                   save states
├── covers/                   your own cover images
├── logs/                     the session log
└── MegaStation.ini           settings
```

## Controls

The PS5 controller as a six-button pad:

| DualSense | Mega Drive |
|---|---|
| D-pad | D-pad |
| Square, Cross, Circle | A, B, C |
| L1, Triangle, R1 | X, Y, Z |
| Options | Start |
| Touchpad (a tap) | Mode |

**Light guns.** Sega's Menacer and Konami's Justifier go in port 2, aimed by pointing the controller at the screen (its
motion sensor): R2 fires, R3 re-centres the aim, hold L2 or Square to aim off the screen (a Justifier reload). The
Menacer also has Cross and Circle (A and B) and Options (Start). Each goes to the games made for it (Menacer 6-Game
Cartridge, T2: The Arcade Game, Body Count...; Lethal Enforcers I and II, Snatcher), or as Settings > Controls > Light gun
says. In Lethal Enforcers the menus are worked from the pad in port 1; its Gun Adjust screen fits the aim to you. BlastEm
has no light guns of its own: MegaStation adds them, and a crosshair where you aim (Settings > Controls: its
style, colour and size, or off) (`cores/blastem/patches`), the way Genesis Plus GX emulates them.

**During a game**, hold the touchpad and press: R2 fast forward, Square screenshot, Triangle start/pause the timer, Circle
reset it. The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu:
touchpad + R3, L3 + R3 or Options + touchpad.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake
git clone <this repository> MegaStation && cd MegaStation
git submodule update --init --recursive third_party/rcheevos
git submodule update --init third_party/swanstation      # its libretro headers
git clone https://github.com/libretro/blastem third_party/blastem
git -C third_party/blastem checkout 1935a966             # the BlastEm this version was tested with
SYSTEM=md make                                           # -> dist/PPSA98645/ and MegaStation-PS5-v<version>.zip
```

`tools/build-blastem.sh` applies MegaStation's changes to BlastEm (`cores/blastem/patches`: the light guns) to a copy.
The first build takes a while: BlastEm generates its CPU interpreters as C, tens of megabytes of it.
`tools/test-blastem.sh` tries the emulator on a PC first (`MD_BIOS=<folder> tools/test-blastem.sh game.chd` for a Sega CD
disc).

## Credits

- **MegaStation-PS5**: JJBurtenshaw.
- **[BlastEm](https://www.retrodev.com/blastem/)**, the emulator: Michael Pavone (GPL v3 or later); its libretro core
  from [libretro/blastem](https://github.com/libretro/blastem).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails);
  bezels from [The Bezel Project](https://github.com/thebezelproject).
- Everything else, with its licence: [`systems/md/THIRD-PARTY.txt`](systems/md/THIRD-PARTY.txt).

**Made with AI.** MegaStation's changes to SwanStationPS5 were written with Anthropic's Claude, directed and tested
on a PS5 by JJBurtenshaw. The logo and the home screen background were made with AI image generation.

## Legal

MegaStation is free software under the GNU General Public License v3 or later ([`LICENSE`](LICENSE)), as are BlastEm
and SwanStationPS5. No BIOS or game is included: use dumps of your own. It is not affiliated with Sega or Sony. Sega,
Mega Drive, Genesis, Sega CD and Mega-CD are trademarks of Sega; PlayStation and PS5 are trademarks of Sony Interactive
Entertainment.
