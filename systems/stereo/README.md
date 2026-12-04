<!-- StereoStation's README: the README.md of the StereoStation repository (release-station.sh copies it there; its paths
     are from the repository's root). -->
<p align="center"><img src="systems/stereo/art/stereostation-logo.png" width="240" alt="StereoStation logo"></p>

# StereoStation-PS5

**The 3D games of the Master System and the NES, in real 3D, for jailbroken PS5**, by JJBurtenshaw.

In the late 1980s Sega and Nintendo both sold 3D glasses: the SegaScope 3-D Glasses for the Master System and the
Famicom 3D System in Japan, shutter glasses that showed each eye its own picture, frame by frame. A handful of games
were made for them, and a few more American NES games did the same with coloured lenses. StereoStation runs those
games with two accurate emulators, [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) and
[Mesen](https://github.com/SourMesen/Mesen) (NES and Famicom), inside the interface of
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) by AngelXex, and keeps the two eyes apart all the way to the
screen: in a PS VR2 headset, on a 3D TV, with anaglyph glasses, or in 2D on any TV. Every other Master System and NES
game runs too, in 2D.

> **Version 0.1: a first look.** The 3D games below are tested on a PC; the app is still being tested on the PS5.

**3D from the start.** Several of these games start in 2D and switch to 3D with a button (Select during a race, or two
buttons held as the console starts). StereoStation switches each one's 3D on for you, as soon as the game can show it,
so every one of them plays in 3D.

## Accuracy first

- **The games' own 3D**: nothing is guessed or added. The SegaScope games write which eye each frame is for to the
  glasses' port, and Gearsystem keeps each eye's picture. Mesen is changed only to note what the Famicom 3D System
  games tell their glasses (the controller port's OUT1 line) and which eye each frame was drawn for.
- **Every frame for its own eye**: the glasses flicked from one eye to the other 60 times a second, so each eye saw 30.
  StereoStation shows each eye every picture drawn for it, and never one meant for the other eye.
- **Two emulators known for accuracy**: Gearsystem (Ignacio Sanchez) and Mesen (Sour), each as a libretro core, chosen
  by the game's file.

## The 3D games

| Game | System | How it does 3D |
|---|---|---|
| Blade Eagle 3-D | Master System | SegaScope 3-D Glasses |
| Maze Hunter 3-D | Master System | SegaScope 3-D Glasses |
| Missile Defense 3-D | Master System | SegaScope 3-D Glasses |
| Out Run 3-D | Master System | SegaScope 3-D Glasses |
| Poseidon Wars 3-D | Master System | SegaScope 3-D Glasses |
| Space Harrier 3-D | Master System | SegaScope 3-D Glasses |
| Zaxxon 3-D | Master System | SegaScope 3-D Glasses |
| Line of Fire | Master System | SegaScope 3-D Glasses, in its hidden 3D mode (switched on for you) |
| Attack Animal Gakuen | Famicom | Famicom 3D System |
| Cosmic Epsilon | Famicom | Famicom 3D System |
| Famicom Grand Prix II: 3D Hot Rally | Famicom Disk System | Famicom 3D System (needs the Disk System's BIOS) |
| Highway Star (Rad Racer) | Famicom | Famicom 3D System |
| JJ (Tobidase Daisakusen Part II) | Famicom | Famicom 3D System |
| Fuuun Shourin Ken: Ankoku no Maou | Famicom Disk System | Famicom 3D System |
| Falsion | Famicom Disk System | Famicom 3D System ("3 Dimension Play" on its title screen, chosen already) |
| Tobidase Daisakusen (3-D WorldRunner) | Famicom Disk System | red and blue frames by turns, as 3-D WorldRunner |
| 3-D WorldRunner, Rad Racer | NES | red and blue frames by turns, for the red/blue glasses that came with them |
| Orb-3D | NES | the Pulfrich effect: one dark lens (see below) |

**Red and blue by turns** (3-D WorldRunner, Rad Racer and Tobidase Daisakusen): in their 3D mode these games draw
a red picture for the left eye, then a green and blue one for the right, and the glasses and the screen's afterglow
did the rest. StereoStation sees the colours change by turns and gives each eye its own, in grey (the lens's colour
taken out), so the 3D works without the flicker: in the headset, on a 3D TV, or with the anaglyph views. When the
game leaves its 3D mode, the picture is back to both eyes, in colour.

**Pulfrich** (Orb-3D): its glasses had a clear left lens and a tinted right one. An eye behind a dark lens sees a
little later, so whatever moves sideways (here the Orb, always swinging back and forth) seems to stand out or sink in.
StereoStation shows the right eye the picture of two frames before.

## The 3D views

Settings > Display > 3D view chooses how both eyes reach you:

| View | For | What you see |
|---|---|---|
| **PS VR2** (Settings > PS VR2) | a PS VR2 headset | each eye its own picture, on a screen floating in the dark |
| **2D** | any TV | the left eye's picture, flat |
| **Red/cyan glasses**, **Red/blue glasses** | anaglyph glasses | both eyes at once, in 3D |
| **3D TV** | a 3D TV or monitor in its side-by-side mode | both eyes side by side, each in its half of the screen |
| **Cross-eyed** | your own eyes | both side by side, the right eye's on the left: cross your eyes until they meet. Not recommended, as it strains the eyes |

With Use PS VR2 on, the 3D is the headset's: 3D view is locked and the TV shows the 2D picture. Turn Use PS VR2 off to
choose a TV view again. Hold Options for a second to bring the screen in front of you again.

## What you need

- **A jailbroken PS5** with [etaHEN](https://github.com/etaHEN/etaHEN) and kstuff loaded.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, loaded at every boot: it puts StereoStation on the
  home screen from `/data/homebrew/PPSA98648/`.
- **An FTP client**, such as etaHEN's FTP server on port 2121 with FileZilla.
- **Your own games**, dumped from cartridges and disks you own: `.sms` (or `.bin`), `.nes`, `.fds`, zipped or not.
- **For Famicom Disk System games only**: its BIOS, `disksys.rom`, in `/data/StereoStation/bios/`.

> **No games, BIOS or other copyrighted data are included with StereoStation, and none will be provided.**

## Getting started

1. **Download** `StereoStation-PS5-v<version>.zip` from the [latest release](../../releases/latest) and extract it: it
   holds the `PPSA98648` folder.
2. **Install the app**: copy the `PPSA98648` folder to `/data/homebrew/` over FTP, then set its permissions to `777`
   (in FileZilla: right-click the folder → *File permissions* → `777`, recurse into subdirectories).
3. **Restart ShadowMountPlus** (or the console). StereoStation appears on the home screen.
4. **Start StereoStation once.** It creates its folders in `/data/StereoStation/` and opens a short setup.
5. **Add your games** to `/data/StereoStation/games/`, all together or in folders of your own.
6. **Restart StereoStation.** The shelf opens with your games: Master System games in their snap cases, NES and Famicom
   games in their cardboard boxes, Disk System games in their clear cases, each at its real size. When a game starts,
   its cartridge comes out of its case or box; a Disk System case's front flips down to the yellow disk inside.

## Controls

| DualSense | Master System | NES |
|---|---|---|
| D-pad (or the left stick) | D-pad | D-pad |
| Cross, Circle | 1, 2 | B, A |
| Create | | Select |
| Options | Pause | Start |

The game menu (save states, settings) opens with the buttons chosen in Settings > Controls > Game menu.

## Building from source

On Linux or WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # the build downloads the PS5's Vulkan driver with gh
git clone <this repository> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ and StereoStation-PS5-v<version>.zip
```

The build clones Gearsystem (`~/Gearsystem`) and Mesen (`~/Mesen`) beside the repository, at the commits this release
was tested on. `tests/stereo_cores_test.c` runs both emulators on a PC and counts each eye's frames
(`tools/make-stereo-test-roms.py` makes two small test cartridges that flash a different colour in each eye).

## Credits

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, the Master System emulator, with its SegaScope 3-D Glasses
  support: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, the NES and Famicom emulator: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, the interface: AngelXex.
- **PS VR2**: the headset library, hmd2, from [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) by Papyszoo.
  In it: the headset's setup and frame submission from [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman);
  the frame pacing from [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline); and the eye
  buffers' tiled memory layout from [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan)'s CPU renderer
  (mpereiraesaa), which StereoStation's own eye drawing uses too.
- Covers, title screens and gameplay pictures from [libretro-thumbnails](https://github.com/libretro-thumbnails).
