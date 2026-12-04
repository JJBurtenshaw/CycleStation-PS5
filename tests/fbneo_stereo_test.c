/*
 * StereoStation: FinalBurn Neo's stereoscopic arcade games on this PC (tools/build-fbneo.sh's host build): each
 * frame's eye (retro_glasses_frame_eye, cores/fbneo/patches), counted, and each eye's picture saved now and then.
 *
 *   fbneo-stereo-test <set.zip> <frames>
 *   FB_PRESS=start@300,coin@200,b@400,...  buttons (coin start up down left right a b x y l r), each held 6 frames
 *   FB_SNAPS=N                             each eye's last picture every N frames (fb-left-NNNNN.ppm, fb-right-...)
 *   FB_ACCEL=N                             R2 held down fully from frame N on (Continental Circus's accelerator)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "libretro.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void fb_retro_set_environment(retro_environment_t);
void fb_retro_set_video_refresh(retro_video_refresh_t);
void fb_retro_set_audio_sample(retro_audio_sample_t);
void fb_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void fb_retro_set_input_poll(retro_input_poll_t);
void fb_retro_set_input_state(retro_input_state_t);
void fb_retro_init(void);
bool fb_retro_load_game(const struct retro_game_info *);
void fb_retro_run(void);
int fb_retro_glasses_frame_eye(void);

static enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static uint32_t *eye[2];
static unsigned eye_w, eye_h;
static int frame_no, counts[3], differ;
static char sysdir[512];

static void log_cb(enum retro_log_level level, const char *f, ...)
{
    if (level < RETRO_LOG_WARN) return;
    va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a);
}

static bool env(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(enum retro_pixel_format *)data; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = log_cb; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = sysdir; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
    default: return false;
    }
}

static uint32_t to_rgb(const void *px, unsigned i)
{
    if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) return ((const uint32_t *)px)[i] & 0xffffff;
    const uint16_t p = ((const uint16_t *)px)[i];
    if (fmt == RETRO_PIXEL_FORMAT_RGB565)
        return ((p >> 11 & 31) * 255 / 31) << 16 | ((p >> 5 & 63) * 255 / 63) << 8 | (p & 31) * 255 / 31;
    return ((p >> 10 & 31) * 255 / 31) << 16 | ((p >> 5 & 31) * 255 / 31) << 8 | (p & 31) * 255 / 31;
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data) return;
    const int e = fb_retro_glasses_frame_eye();
    ++counts[e + 1];
    if (w != eye_w || h != eye_h) {
        eye_w = w, eye_h = h;
        for (int k = 0; k < 2; ++k) eye[k] = calloc((size_t)w * h, 4);
    }
    for (int k = 0; k < 2; ++k) {
        if (e >= 0 && k != e) continue;
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x)
                eye[k][y * w + x] = to_rgb((const uint8_t *)data + y * pitch, x);
    }
    if (e >= 0 && memcmp(eye[0], eye[1], (size_t)w * h * 4)) ++differ;
}
static unsigned long long loudness; /* the sound's, summed: 0 for silence (SubRoc-3D without its samples) */
static void audio(int16_t l, int16_t r) { loudness += (unsigned)abs(l) + (unsigned)abs(r); }
static size_t audio_batch(const int16_t *d, size_t n)
{
    for (size_t i = 0; i < n * 2; ++i) loudness += (unsigned)abs(d[i]);
    return n;
}
static void poll(void) {}

static int16_t input(unsigned p, unsigned d, unsigned i, unsigned id)
{
    (void)i;
    static const char *const names[] = {"b", "y", "coin", "start", "up", "down", "left", "right", "a", "x", "l", "r"};
    const char *list = getenv("FB_PRESS");
    const char *accel = getenv("FB_ACCEL");
    if (!p && accel && frame_no >= atoi(accel)) {
        if ((d & RETRO_DEVICE_MASK) == RETRO_DEVICE_ANALOG && i == RETRO_DEVICE_INDEX_ANALOG_BUTTON && id == RETRO_DEVICE_ID_JOYPAD_R2)
            return 0x7fff;
        if ((d & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD && id == RETRO_DEVICE_ID_JOYPAD_R2) return 1;
    }
    if (p || (d & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD || !list) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        int16_t m = 0;
        for (unsigned k = 0; k < 16; ++k) m |= input(p, d, i, k) << k;
        return m;
    }
    if (id >= 12) return accel && frame_no >= atoi(accel) && id == RETRO_DEVICE_ID_JOYPAD_R2;
    for (const char *c = list; c && *c; c = strchr(c, ',') ? strchr(c, ',') + 1 : NULL) {
        const size_t n = strlen(names[id]);
        const char *at = strchr(c, '@');
        if (at && (size_t)(at - c) == n && !strncmp(c, names[id], n) && frame_no >= atoi(at + 1) && frame_no < atoi(at + 1) + 6)
            return 1;
    }
    return 0;
}

static void snap(const char *name, int e)
{
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6\n%u %u\n255\n", eye_w, eye_h);
    for (unsigned k = 0; k < eye_w * eye_h; ++k) { fputc(eye[e][k] >> 16, f); fputc(eye[e][k] >> 8 & 255, f); fputc(eye[e][k] & 255, f); }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: %s <set.zip> <frames>\n", argv[0]); return 2; }
    snprintf(sysdir, sizeof(sysdir), "%s", argv[1]);
    char *slash = strrchr(sysdir, '/');
    if (slash) *slash = '\0'; else strcpy(sysdir, ".");
    fb_retro_set_environment(env); fb_retro_init();
    fb_retro_set_video_refresh(video); fb_retro_set_audio_sample(audio); fb_retro_set_audio_sample_batch(audio_batch);
    fb_retro_set_input_poll(poll); fb_retro_set_input_state(input);
    struct retro_game_info info = {argv[1], NULL, 0, NULL};
    if (!fb_retro_load_game(&info)) { fprintf(stderr, "the core refused %s\n", argv[1]); return 1; }
    const int frames = atoi(argv[2]);
    const int snaps = getenv("FB_SNAPS") ? atoi(getenv("FB_SNAPS")) : 0;
    for (frame_no = 0; frame_no < frames; ++frame_no) {
        fb_retro_run();
        if (snaps && (frame_no + 1) % snaps == 0 && eye[0]) {
            char name[64];
            snprintf(name, sizeof(name), "fb-left-%05d.ppm", frame_no + 1); snap(name, 0);
            snprintf(name, sizeof(name), "fb-right-%05d.ppm", frame_no + 1); snap(name, 1);
        }
    }
    printf("%s, %ux%u: %d frames for both eyes, %d left, %d right; the eyes differed in %d\n", argv[1], eye_w, eye_h,
           counts[0], counts[1], counts[2], differ);
    printf("sound: %llu (0: silent)\n", loudness);
    return 0;
}
