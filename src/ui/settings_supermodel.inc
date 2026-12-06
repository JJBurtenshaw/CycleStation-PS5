/*
 * Supermodel's shelf (STATION_EMBEDDED, src/profiles/supermodel.h) - Settings' rows, included by settings_screen.c.
 * The shelf only picks the game: Supermodel runs it, with its own settings in its own menu (the touchpad in a game).
 * So the shelf keeps its look, library, NFS shares and people, and none of the rows about playing (the Display,
 * Graphics and Controls tabs are left out in settings_screen.c, and the playing rows below).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

static const Row SUPERMODEL_LAUNCH[] = {
    {NULL, "Disc animation", "When a game starts, its disc slides out of the case and spins.",
     K_TOGGLE, APPLY_NOW, SP_NONE, true, BOOL_FIELD(disc_animation), OFF_ON, 2, 0, NULL},
};

#if defined(STATION_CASE_CHOICE)
static const char *const SUPERMODEL_CASE_STYLES[] = {"Jewel case", "DVD case", "By cover"};

static const Row SUPERMODEL_CASES[] = {
    {NULL, "Case style", "The cases on the shelf: CD jewel cases (and tall ones, as Case size says), DVD cases, or by cover: a DVD-shaped cover gets a DVD case, a tall one a tall case, a square one a jewel case.",
     K_CHOICE, APPLY_NOW, SP_NONE, true, INT_FIELD(case_style), SUPERMODEL_CASE_STYLES, 3, 0, NULL},
};
#endif

static const Row SUPERMODEL_VERSION[] = {
    {SwanStationPS5_TITLE, "Version", "Supermodel-PS5's shelf: StubStation's interface by JJBurtenshaw, for Supermodel's games. Supermodel's own settings are in its menu: the {Touchpad} in a game.",
     K_INFO, APPLY_NOW, SP_VERSION, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const Row SUPERMODEL_CREDITS[] = {
    {NULL, "Made by", "Supermodel-PS5, by JJBurtenshaw.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"JJBurtenshaw"}, 1, 0, NULL},
    {NULL, "Emulator", "Supermodel, the Sega Model 3 emulator, by Bart Trzynadlowski, Nik Henson, Ian Curtis and others.",
     K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD, (const char *const[]){"Supermodel team"}, 1, 0, NULL},
    {NULL, "Interface", "The interface, SwanStationPS5's, by AngelXex.", K_INFO, APPLY_NOW, SP_CREDIT, true, NO_FIELD,
     (const char *const[]){"AngelXex"}, 1, 0, NULL},
};

static const Row SUPERMODEL_PEOPLE[] = {
    {"People", "Who's playing", "Profiles: each person keeps their own play time and favourites on the shelf. Games and covers are shared.",
     K_ACTION, APPLY_NOW, SP_WHO, true, NO_FIELD, NULL, 0, 0, NULL},
};

static const StationSwap STATION_SWAPS[] = {
    DROP(LIBRARY, "Memory cards"),
    SWAP(LIBRARY, "Disc animation", SUPERMODEL_LAUNCH),
#if defined(STATION_JEWEL_ONLY) || defined(STATION_DVD_ONLY)
    DROP(LIBRARY, "Case size"),
#endif
    DROP(LIBRARY, "Ask when a disc is put in"),
    DROP(LIBRARY, "Install to external memory"),
    DROP(LIBRARY, "Restart after a game"),
    DROP(LIBRARY, "Load whole disc into memory"),
    DROP(LIBRARY, "Keep disc copies on the console"),
    DROP(SYSTEM, "Start BIOS"),
    DROP(SYSTEM, "Region"),
    DROP(SYSTEM, "Fast CD loading"),
    DROP(SYSTEM, "PS1 startup intro"),
    DROP(SYSTEM, "Known game fixes"),
    DROP(SYSTEM, "Quick resume"),
    DROP(SYSTEM, "Rewind"),
    DROP(SYSTEM, "Run-ahead"),
    DROP(SYSTEM, "Auto-save"),
    DROP(SYSTEM, "Ask when a disc is put in"),
    DROP(SYSTEM, "Install to external memory"),
    DROP(SYSTEM, "Restart after a game"),
    DROP(SYSTEM, "Load whole disc into memory"),
    DROP(SYSTEM, "Keep disc copies on the console"),
    DROP(SYSTEM, "Unlock /data with etaHEN"),
    SWAP(SYSTEM, "Who's playing", SUPERMODEL_PEOPLE),
    DROP(SOUND, "Sound delay"),
    SWAP(ABOUT, "Version", SUPERMODEL_VERSION),
    DROP(ABOUT, "BIOS"),
    DROP(ABOUT, "Setup at next start"),
    DROP(ABOUT, "Run setup again"),
    SWAP(ABOUT, "Created by", SUPERMODEL_CREDITS),
    DROP(ABOUT, "Check for updates"),
    DROP(ABOUT, "Check when " SwanStationPS5_TITLE " starts"),
};

static const StationAdd STATION_ADDS[] = {
    ADD(ABOUT, true, STATION_CREDITS_FIRST),
#if defined(STATION_CASE_CHOICE)
    ADD(LIBRARY, false, SUPERMODEL_CASES),
#endif
};
