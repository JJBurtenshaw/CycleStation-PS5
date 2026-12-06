/*
 * Station inside another app (STATION_EMBEDDED, tools/build-embedded.sh): the shelf and its menus run in the host
 * app's process, on the host's screen, and a game picked there is handed back to the host, which runs it with its own
 * emulator. The host (Supermodel's PS5 app) provides the embed_* functions; the Station provides station_embedded_run.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef STATION_EMBED_H
#define STATION_EMBED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- the Station's side */

/* Shows the shelf until a game is picked (returns 1, its path in path) or the player leaves (returns 0: Settings >
 * Quit, or Options held). The first call starts the interface; later calls come back to it as it was left. The host's
 * screen must be open. Sound is the Station's own while it runs and closed when it returns. */
int station_embedded_run(char *path, size_t size);

/* ---------------------------------------------------------------- the host's side */

/* The host's Vulkan screen: the objects the interface draws with (as void*: VkInstance, VkPhysicalDevice, VkDevice,
 * VkQueue), its colour format (VkFormat), size, and frames in flight, and vkGetInstanceProcAddr. The screen draws
 * with dynamic rendering into its own images. */
typedef struct
{
    void *instance, *gpu, *device, *queue;
    uint32_t family;
    int format;
    int width, height;
    int frames;
    void *get_instance_proc_addr;
} EmbedScreen;
bool embed_screen(EmbedScreen *screen);

/* One frame drawn by draw, called twice with a VkCommandBuffer: phase 0 before the screen's rendering begins (uploads
 * and barriers), phase 1 inside it, the screen's image cleared to black. slot: the frame in flight
 * (0..frames-1), whose earlier use the GPU has finished. Paced by the screen. */
typedef void (*EmbedDrawFn)(void *command_buffer, int phase, int slot, void *user);
bool embed_present(EmbedDrawFn draw, void *user);
/* A picture drawn by the CPU (R, G, B, A bytes), fitted to the screen: for when the GPU interface can't start. */
bool embed_present_rgba(const uint32_t *pixels, int width, int height, int pitch_pixels);
double embed_display_hz(void);
const char *embed_describe(void); /* "3840x2160 @ 119.88 Hz" */

/* The games: the folder the shelf lists (the host's ROM folder), and a game's title by its file's path; false when
 * the host doesn't know the file as a game (it is left off the shelf: a BIOS or a part of another set). */
const char *embed_games_dir(void);
bool embed_game_title(const char *path, char *title, size_t size);

#ifdef __cplusplus
}
#endif

#endif
