# StereoStation's 3D: how each kind is found

StereoStation runs the 3D games of the Master System, the NES, the Famicom and the Famicom Disk System with two cores,
and turns each kind of 3D they used into a picture for each eye. From there the eyes take the same road as
RedStation's: the TV's views (`src/core/stereo_rgb.c`, `stereo_rgb_view`) and the PS VR2 headset (`src/core/vr_eyes.c`,
`src/platform/vr/vr.cpp`; see [REDSTATION-VR.md](REDSTATION-VR.md)). This is a map of the code for each kind, and how
each was checked.

## The games listed

Only the 3D games are listed (`src/core/stereo_titles.h`, used by `src/library.c`'s `image_rank`): a file's name, its
letters and digits only and in lower case, must hold one of their titles (`outrun3d`, `tobidase`, `radracer` but not
`radracerii`...). StereoStation isn't a general Master System or NES emulator.

## The cores

| Files | Core | Built by | Prefix |
|---|---|---|---|
| `.sms`, `.bin` | Gearsystem (drhelius), commit 103beac | `tools/build-gearsystem.sh` | `sm_` |
| `.nes`, `.unf`, `.fds` | Mesen 1 (Sour), commit e1180957 | `tools/build-mesen.sh` | `ns_` |

`stereo_core_for` (`src/core/host.c`) picks the core by the file's extension. Mesen's `retro_init` must run before its
callbacks are set (it crashed on load otherwise). Options (`apply_stereo_options`):

- `gearsystem_glasses` "Side by Side (Full)", `gearsystem_glasses_swap` "Disabled": a SegaScope game's two eyes come out
  side by side, each at full width; any other game comes out once.
- `gearsystem_aspect_ratio` "4:3 DAR" and `gearsystem_hide_left_bar` "Auto": a TV's shape, the blank column at the
  left most games keep hidden (`host_aspect` halves the side-by-side picture's width to one eye's).
- `mesen_fdsautoinsertdisk` "enabled": the disk side a Disk System game asks for is put in;
  `mesen_fdsfastforwardload` (Settings > System > Fast disk loading, on by default): Mesen runs 10 frames for each one
  shown while the disk is read or changed. Its BIOS, `disksys.rom`,
  is read from `/data/StereoStation/bios/`.

Both cores get the console's own pad in both ports, `RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 0)`
(`apply_devices_for`, src/core/host.c): the app's analog default, analog subclass 1, is Gearsystem's Sports Pad, a trackball. For
Gearsystem `input_state_cb` sends Options as button 1 (the Master System's games start with it), Create as the
console's Pause (Gearsystem's Start), and never Select (Gearsystem's Reset).

The Light Phaser (`controls_gun_for`: Missile Defense 3-D, or Settings >
Controls > Light gun) goes in Gearsystem's port 1 as `RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0)`, aimed by the
controller's motion sensor (`controls.c`). Gearsystem scales the aim to its frame's width, which holds both eyes in a
3D game, so `input_state_cb` halves it then (`stereo_sbs`). Its crosshair is Gearsystem's own
(`gearsystem_lightgun_crosshair`), drawn into each eye's picture so it shows in the headset; the app's isn't drawn.
Checked on the PC: Missile Defense 3-D scores hits where it's aimed (`STEREO_GUN` in `tests/stereo_cores_test.c`).

## The four kinds

**SegaScope (Gearsystem, unchanged).** A game writes which shutter to open to `$FFF8` before each frame. Gearsystem's
own glasses support keeps each eye's latest picture and sends both side by side every frame; `stereo_frame` cuts them
apart.

**Famicom 3D System (Mesen, patched).** `cores/mesen/patches/0001-famicom-3d-system.patch`: `ControlManager::WriteRAM`
keeps OUT1 (bit 1 of a write to `$4016`); `LibretroRenderer::UpdateFrame` records it as each frame is sent, and
`retro_glasses_frame_eye` (`ns_retro_glasses_frame_eye`) returns it: 0 left, 1 right, -1 both (a game that hasn't
flipped it within 8 frames isn't using the glasses). The host keeps each eye's latest frame.
`0002-ps5-little-endian.patch` only tells Mesen the PS5 is little-endian (it has no `endian.h`).

**Colour by turns (any core's picture).** `stereo_rgb_colour_eye`: each frame's redness (red minus the larger of green
and blue, every other pixel), compared with the last frame's. A change of 8 a pixel or more, the other way from the
last, is a turn: +1, up to 12; a frame without one is -2. At 6 the frames are split (the redder one the left eye's)
until the count is back to 0. `grey_eye` makes each eye grey from its brightest channel, so both are equally bright.
The −2 keeps a picture whose colours change every other frame for a moment (the Disk System's start-up screen) from
counting up.

**Pulfrich (a delay).** `stereo_rgb_set_delay(2)`: the left eye is the frame just drawn, the right eye the one two
frames before, from a ring of `STEREO_RGB_MAX_DELAY` (4) frames.

**Eye alignment.** `stereo_rgb_set_shift` (Settings > Display > Eye alignment, per game, −24 to +24): the left eye's
picture moved left by half, the right eye's right by the rest (+), the uncovered edge black, before the headset and
the TV views get them.

## Games that start in 2D

`STEREO_GAMES` (`src/core/host.c`) finds a game by its file name (lower case, `_` read as a space) and, before every
frame (`run_core` → `stereo_game_frame`), keeps one RAM byte (or two) at its 3D value, only while another byte says
the game is in the right place, or holds buttons for its first frames:

| Name in the file | RAM | Only while | Other |
|---|---|---|---|
| `rad racer` (not ` ii`), `highway star` | `$E0` = `$FF` | `$33` isn't 0 (a race: 1 at the start, 2 driving), else `$E0` = 0 | |
| `worldrunner`, `world runner`, `tobidase daisakusen` (JJ too) | `$2A` = 1 | | |
| `hot rally` | `$32` = `$33` = 1 | | its status bar (rows 184 on, drawn in the right eye's frames only) to the left eye too |
| `ankoku no maou` | `$C6` = 1 | | |
| `line of fire` | | | 1 and 2 held for 90 frames |
| `orb-3d`, `orb 3d` | | | right eye 2 frames behind |

Each byte was found on the PC with `tests/stereo_cores_test.c`: `STEREO_RAM` dumps the RAM before and after the game's
own button, `STEREO_POKE` (`F:ADDR=V?IF=W`) holds a byte from frame F to check it, `STEREO_PRESS` presses buttons on
given frames, `STEREO_TRACE` prints each frame's eye.

## The arcade's shutter glasses games (your own builds only)

`make SYSTEM=stereo STEREO_ARCADE=1` adds a third core, FinalBurn Neo, for the arcade's three games with LCD shutter
glasses, and Wyvern F-0:

| Zip | Game | Shutter line (from MAME) | Driver |
|---|---|---|---|
| `subroc3d.zip` | SubRoc-3D (Sega, 1982) | 8255 PPI 0 port B bit 4 | `burn/drv/sega/d_turbo.cpp` |
| `tceptor2.zip` (+ `tceptor.zip`) | 3-D Thunder Ceptor II (Namco, 1986) | write to `$4800`, bit 0 | `burn/drv/pre90s/d_tceptor.cpp` |
| `contcirc.zip`, `contcircu.zip`, `contcircua.zip`, `contcircj.zip` | Continental Circus (Taito, 1987) | write to `$090000`, bits 4 and 5 (on, and flip at each vblank) | `burn/drv/taito/d_taitoz.cpp` |
| `wyvernf0.zip`, `wyvernf0a.zip` | Wyvern F-0 (Taito, 1985) | none: two monitors mixed by a half-silvered mirror | `burn/drv/taito/d_wyvernf0.cpp` |

- Not in a normal build, and a build with it isn't to be shared: FinalBurn Neo's licence forbids selling it and asking
  for donations, which can't be added to the GPL that StereoStation, Gearsystem and Mesen are under.
- `tools/build-fbneo.sh` builds `cores/fbneo/Makefile.stereo`'s subset (those three drivers, their CPUs and sound
  chips) from libretro's FBNeo, as `fb_retro_*`. `FBNEO_SOURCE` points at the checkout (default `third_party/fbneo`).
- `cores/fbneo/patches`: `BurnGlassesShutter` (`burn.h`) gives `retro_glasses_frame_eye` each frame's eye from the
  game's shutter line (both, in 2D, once it hasn't changed for 8 frames); each game's 3D switch on by default (its DIP
  switch: SubRoc-3D's "Screen", Thunder Ceptor II's "3D", Continental Circus's "3D Effects").
- Wyvern F-0's cabinet showed the ground (the background and the ground's sprites) on one monitor and the air (your
  jet, the air's sprites, the score) on another, seen floating over it in a half-silvered mirror. Its driver now draws
  the two apart and makes both eyes from them, the air's layer 4 pixels each way (nearer), into one frame twice as
  tall (448 rows), which turned upright puts the eyes side by side. FinalBurn Neo leaves turning a vertical game
  upright to the frontend (`RETRO_ENVIRONMENT_SET_ROTATION`): `stereo_turn` in `src/core/host.c` does it.
- The zips are passed to FinalBurn Neo as they are (`stereo_arcade` in `src/core/host.c`). SubRoc-3D's sounds are
  all samples (MAME's `subroc3d.zip` samples set): in a `samples` folder beside the game's zip (looked in first:
  `cores/fbneo/patches`, libretro.cpp), or `/data/StereoStation/bios/fbneo/samples/subroc3d.zip`. Without them it
  plays in silence (checked on the PC: `tests/fbneo_stereo_test.c` prints how loud the sound was).
- On the shelf: an Arcade tab, and each game as a flat poster in a black frame (`draw_poster`, `src/ui/coverflow.c`):
  its flyer when the art beside the game has one, else a poster made from its name, maker and year.
- A game's ROM sets (Continental Circus's World, USA and Japanese ones; Wyvern F-0's two) are one game on the shelf, its
  best set beside it (`stereo_arcade_set`, `src/core/stereo_titles.h`); as it starts, a menu offers the others, on the
  best one or the one picked last. No quick resume for those games: a state of one set doesn't fit another.
- Controls: FinalBurn Neo's "Classic" pad. Create is the coin, Options is start; Continental Circus steers with the
  left stick, with the accelerator on R2.
- Checked on the PC (`tests/fbneo_stereo_test.c`): all three alternate eyes, frame by frame (Continental Circus once a
  race starts). Which eye is which is not checked yet.

## Checking

- `tests/stereo_cores_test.c` (built with `stereo_rgb.c`) with `tools/make-stereo-test-roms.py`: two test cartridges,
  one per core, that flash a different colour in each eye; the test runs them as the app does and counts each eye's
  frames.
- The real games, on the PC: every SegaScope game, Attack Animal Gakuen, Cosmic Epsilon, Falsion, Highway Star, JJ,
  3D Hot Rally and Ankoku no Maou in alternating eyes; 3-D WorldRunner, Rad Racer and Tobidase Daisakusen split by
  colour; Line of Fire in 3D with the buttons held; no 2D game split by mistake.
