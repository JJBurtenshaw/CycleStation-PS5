# RedStation in a PS VR2 headset: the plan

RedStation is the Virtual Boy with Beetle VB. It isn't released until its PS VR2 view works without fault: this is how
it's built towards that, and what's done.

## Where it stands

**Stage 1, the TV (done in 0.1.0).** The app, the emulator and the two eyes:

- Beetle VB always draws both eyes side by side, in white (`apply_vb_options` in `src/core/host.c`): its accurate CPU,
  its own OpenGL VR view left out of the build (`tools/build-beetle-vb.sh`).
- `src/core/stereo.c` splits each frame into a picture for each eye (384 x 224 brightnesses), and those two pictures
  are the frame from then on. The TV's views are made from them: one eye in 2D, red/cyan and red/blue anaglyph, a 3D
  TV's side by side (each eye centred in its half of a 16:9 picture, so the TV's stretch keeps the game's parallax), and
  cross-eyed; coloured red on black, or white, green, amber or blue. None of it touches the emulator, so any view can be
  chosen while a game runs, paused or not.
- Tested on a PC: `tools/test-beetle-vb.sh game.vb` runs the core as the app does and writes every view of the last
  frame (`build/beetle-vb-test/view-*.ppm`); `make test-stereo` checks the views pixel by pixel.

**Stage 2, the headset (next).** Each eye's picture goes to its own screen in the headset.

## How the headset part fits

The headset needs exactly what stereo.c already keeps: `stereo_eye(STEREO_LEFT / STEREO_RIGHT)`, one picture an eye,
with a frame counter. Nothing about the emulator changes for VR.

The PS VR2 side comes from [photo-splat-vr](https://github.com/Papyszoo/photo-splat-vr) (GPL-3.0, credited, with what
it credits: PS5VR and HLA-PSVR2 by theghostonline): its `platform/ps5/hmd2` library, about 2,500 lines, which

- loads the PS5's own VR modules (libSceHmd2, libSceVrTracker2) at run time, with each firmware's export table
  (5.50 to 13.60);
- opens the headset's VideoOut port (bus 32) with three eye buffers, side by side, that the app draws into with RADV;
- submits each frame through the PS5's reprojection at the headset's 120 Hz, with the head pose it was drawn for;
- says when the headset is put on, taken off, switched on or off.

The plan, step by step, each one tried on the console before the next:

1. **Bring the library in** as `src/platform/vr/` (C++, compiled into every app's build like the rest of `src/`, but only
   called by RedStation), with a C header of our own: `vr_open`, `vr_frame(left, right)`, `vr_close`, `vr_headset_on`.
   No other app's code changes.
2. **A test scene first**: Settings > Display > 3D view gets *PS VR2*. With it, the first test only puts a fixed grey
   frame and a crosshair in each eye: proof that the session opens, the frames arrive at 120 Hz, and the TV keeps
   RedStation's own picture (the app's Vulkan output on the main VideoOut port, beside the headset's on bus 32; this is
   the one thing photo-splat-vr doesn't do the same way, as it writes the TV's picture itself).
3. **The game in the headset**: each frame, each eye's picture is drawn, red on black, onto a screen in the dark, its
   size and distance as in the Virtual Boy's visor (a comfortable default, then Settings to make it larger, nearer or
   further). The screen stays in front of your eyes wherever you look (head-locked), as the Virtual Boy's visor did.
4. **Its own pace in both**: the game runs at 50.27 Hz, the headset at 120 Hz. Reprojection shows the newest frame at
   every refresh, so no frame is skipped; the TV keeps its VRR.
5. **Put on, taken off**: headset on during a game, the game moves to the headset; off, back to the TV, the game never
   stopping. The menus show on the TV and, flat, in the headset.
6. **Every firmware the library knows**: tried on yours first (which firmware is it?), then on as many others as testers
   have.

## What "without fault" means here

Before release, each of these is checked on the console:

- A whole game played in the headset (Wario Land, an hour), no frame dropped, no judder, nothing uncomfortable: both
  eyes always the same frame, never one eye a frame behind.
- The depth right: the right picture in the right eye (a test of the eyes swapped is on the list: it's easy to get
  backwards and it hurts).
- Put on and taken off ten times during a game, switched off and on, with no crash and the game never stopping.
- Every 3D view on the TV still right, and every other Station app unchanged.
- Starting with no headset, with one plugged in but off, and on a firmware the library doesn't know: the TV, as now.

## What isn't decided yet

- The screen's default size and distance, best judged in the headset.
- Head-locked (the screen moves with your head, as the Virtual Boy did) or fixed in the room (you can look around it,
  with a button to bring it back in front of you). Head-locked comes first; the other is worth trying in the headset.
- Whether to offer a "big screen in VR" for the other Station apps once RedStation's works (the same library, a flat
  picture instead of two).
