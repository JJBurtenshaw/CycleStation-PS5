// StereoStation's FinalBurn Neo subset: the PGM2 card slots the libretro front end (retro_pgm2_cards.cpp) refers to,
// with no PGM2 driver built (Makefile.stereo)
#include "burnint.h"

UINT8 *Pgm2Cards[4] = {NULL, NULL, NULL, NULL};
INT32 Pgm2ActiveCardSlot = 0;
INT32 pgm2GetCardRomTemplate(UINT8 *, INT32) { return 0; }

// and the Neo Geo's and the CD systems' (no such driver here)
UINT8 NeoSystem = 0;
bool IsNeoGeoCD() { return false; }
TCHAR *CDInfo_GamePrefix() { static TCHAR none[] = _T(""); return none; }
INT32 SegaCDInfo_Init() { return 0; }
INT32 PceCDInfo_Init() { return 0; }
INT32 NeoCDInfo_Init() { return 0; }
INT32 CDInfo_ChangeDisc(const TCHAR *) { return 1; }
