/*
 * StereoStation: the 3D games it plays, by their file names (src/library.c lists these and no other games). Every 3D game
 * released for the SegaScope 3-D Glasses, the Famicom 3D System, the American NES's red and blue glasses and Orb-3D's
 * Pulfrich glasses, and the arcade's shutter games. A name is matched with its letters and digits only, lower case
 * ("Out Run 3-D (USA).sms" as "outrun3dusasms"), so No-Intro's, TOSEC's and other spellings all match.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_STEREO_TITLES_H
#define STATION_STEREO_TITLES_H

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

static inline bool stereo_title_known(const char *path)
{
    static const char *const TITLES[] = {
        /* Master System: the SegaScope 3-D Glasses */
        "bladeeagle", "mazehunter", "missiledefense", "outrun3d", "poseidonwars", "spaceharrier3d", "zaxxon3d",
        "lineoffire",
        /* Famicom: the Famicom 3D System */
        "attackanimal", "cosmicepsilon", "falsion", "highwaystar", "tobidase", "hotrally", "ankokunomaou",
        /* NES: red and blue glasses; Orb-3D's Pulfrich glasses */
        "worldrunner", "radracer", "orb3d",
        /* the arcade's (FinalBurn Neo's sets) */
        "subroc3d", "tceptor2", "contcirc"};
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char flat[256];
    size_t n = 0;
    for (const char *p = base; *p && n + 1 < sizeof(flat); ++p)
        if (isalnum((unsigned char)*p))
            flat[n++] = (char)tolower((unsigned char)*p);
    flat[n] = '\0';
    if (strstr(flat, "radracerii") || strstr(flat, "radracer2"))
        return false; /* (no 3D) */
    if (!strncmp(flat, "jj", 2) && (base[2] == ' ' || base[2] == '_' || base[2] == '(' || base[2] == '.'))
        return true; /* JJ: Tobidase Daisakusen Part II */
    for (size_t i = 0; i < sizeof(TITLES) / sizeof(TITLES[0]); ++i)
        if (strstr(flat, TITLES[i]))
            return true;
    return false;
}

#endif
