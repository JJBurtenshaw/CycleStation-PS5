/*
 * RedStation - the PS VR2 headset view: the Virtual Boy's two eyes, each on its own screen in the headset, as the
 * Virtual Boy's visor showed them (src/platform/vr/vr.h; the plan: docs/REDSTATION-VR.md).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The headset side is Photo Splat VR's hmd2 library (third_party/hmd2): it loads the PS5's VR modules, opens the
 * headset's VideoOut port (bus 32) with three eye buffers in CPU-written direct memory, and submits each frame
 * through the PS5's reprojection (60 frames a second, each shown twice at the headset's 120 Hz). The TV keeps the
 * app's own picture (its Vulkan output on the main port), so the interface and the TV's 3D view go on as before.
 *
 * Everything runs on a thread of its own, never the emulation's or the interface's:
 *   - while Settings > PS VR2 is off, nothing (no VR module is even loaded);
 *   - on, and no session: hmd2::init, and when that fails (no headset, or one switched off), a cheap probe every few
 *     seconds (hmd2::headset_ready) until one is there;
 *   - in a session: each frame, the eyes as the game last drew them (src/core/stereo.c, stereo_copy_eyes) are drawn
 *     on a screen in front of each eye, coloured as the LEDs; the headset switched off ends the session (the TV goes
 *     on as ever) and the probe starts again.
 *
 * The screen: head-locked (it stays in front of the eyes wherever the head turns, as in the Virtual Boy), because
 * each frame is submitted with the pose it was predicted for, so reprojection holds it there. Its width is an angle
 * (Settings > PS VR2 > Screen size), its distance (Distance) where the two eyes' screens converge: each eye's
 * picture sits half the eyes' distance apart (63 mm) at that distance, so the Virtual Boy's own parallax is depth
 * around it. Placed by the headset's own field of view (hmd2::field_of_view: the tangents out, in, up and down).
 *
 * The eye buffers are tiled (64 KiB R_X tiles): each screen pixel's byte offset is worked out once, when the size or
 * the distance changes (a table), and a buffer is drawn again only when the game has drawn a new frame since (or the
 * colour changed). With the Virtual Boy's 50 frames a second, about a million pixel writes a frame at most.
 */
#include "vr.h"

extern "C"
{
#include "../../SwanStationPS5.h"
#include "../../core/stereo.h"
}

#if defined(STATION_VR)

#include "../../../third_party/hmd2/hmd2.h"

#include <atomic>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern "C" int sceSysmoduleLoadModule(uint32_t id);

namespace
{
int preload_rc[2] = {1, 1}; /* vr_preload's sceSysmoduleLoadModule results (1: not tried) */

constexpr float kHalfIpd = 0.0315f;                                /* half of 63 mm, the eyes' usual distance */
constexpr float kSizeDegrees[4] = {36.0f, 48.0f, 60.0f, 72.0f};     /* Screen size: small, medium, large, huge */
constexpr float kDistanceMetres[3] = {1.0f, 2.0f, 4.0f};            /* Distance: near, middle, far */
constexpr uint64_t kProbeUs = 4000000;                              /* a headset looked for again every 4 s */
constexpr uint64_t kStatusUs = 2000000;                             /* the session's headset checked every 2 s */

std::atomic<bool> want_on{false}, stop_thread{false};
std::atomic<int> want_size{1}, want_distance{1}, want_colour{0}, state{VR_OFF};
pthread_t thread;
bool thread_started;

uint64_t now_us()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

void hmd2_log(const char *line)
{
    SwanStationPS5_log("vr: %s", line);
}

/* one eye's screen in the eye buffer: its rectangle, each pixel's byte offset, and the eye picture's column and row
 * each of its columns and rows shows */
struct Screen
{
    int x0 = 0, y0 = 0, w = 0, h = 0;
    uint32_t *offset = nullptr;
    uint16_t *src_x = nullptr, *src_y = nullptr;

    void free_all()
    {
        free(offset);
        free(src_x);
        free(src_y);
        offset = nullptr;
        src_x = src_y = nullptr;
        w = h = 0;
    }
};

Screen screens[2];
int geometry_size = -1, geometry_distance = -1;
unsigned geometry_version;

/* per eye buffer: what was last drawn into it */
struct Drawn
{
    unsigned version = ~0u;
    uint32_t serial = ~0u;
    int colour = -1;
};
Drawn drawn[4];

uint8_t eye_left[STEREO_EYE_W * STEREO_EYE_H], eye_right[STEREO_EYE_W * STEREO_EYE_H];
uint32_t eye_serial; /* 0: no game's frame (the empty screen) */
uint32_t lut[256];
int lut_colour = -1;

bool build_geometry(int size, int distance, uint32_t buffer_width)
{
    const int eye_w = hmd2::eye_size(), eye_h = hmd2::eye_height();
    hmd2::Fov fov = hmd2::field_of_view();
    if (!(fov.out > 0.1f && fov.in > 0.1f && fov.top > 0.1f && fov.bottom > 0.1f))
        fov = {1.2f, 1.2f, 1.2f, 1.2f}; /* (a headset that gave none: a plain 100 degrees) */
    const float half_w = tanf(kSizeDegrees[size & 3] * 3.14159265f / 360.0f);
    const float half_h = half_w * (float)STEREO_EYE_H / (float)STEREO_EYE_W;
    const float centre = kHalfIpd / kDistanceMetres[distance % 3];
    for (int e = 0; e < 2; ++e)
    {
        Screen &s = screens[e];
        s.free_all();
        /* the left eye's left is its outer side, the right eye's its inner; the screen's middle to the nose's side by
         * half the eyes' distance at the chosen distance */
        const float left = e == 0 ? fov.out : fov.in, right = e == 0 ? fov.in : fov.out;
        const float c = e == 0 ? centre : -centre;
        int x0 = (int)lroundf((c - half_w + left) / (left + right) * eye_w);
        int x1 = (int)lroundf((c + half_w + left) / (left + right) * eye_w);
        int y0 = (int)lroundf((fov.top - half_h) / (fov.top + fov.bottom) * eye_h);
        int y1 = (int)lroundf((fov.top + half_h) / (fov.top + fov.bottom) * eye_h);
        x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0;
        x1 = x1 > eye_w ? eye_w : x1, y1 = y1 > eye_h ? eye_h : y1;
        if (x1 - x0 < 8 || y1 - y0 < 8)
            return false;
        s.x0 = x0, s.y0 = y0, s.w = x1 - x0, s.h = y1 - y0;
        s.offset = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)s.w * (size_t)s.h);
        s.src_x = (uint16_t *)malloc(sizeof(uint16_t) * (size_t)s.w);
        s.src_y = (uint16_t *)malloc(sizeof(uint16_t) * (size_t)s.h);
        if (!s.offset || !s.src_x || !s.src_y)
            return false;
        for (int x = 0; x < s.w; ++x)
            s.src_x[x] = (uint16_t)(((2 * x + 1) * STEREO_EYE_W) / (2 * s.w)); /* nearest: the pixels sharp */
        for (int y = 0; y < s.h; ++y)
            s.src_y[y] = (uint16_t)(((2 * y + 1) * STEREO_EYE_H) / (2 * s.h));
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x)
                s.offset[(size_t)y * s.w + x] =
                    (uint32_t)hmd2::pixel_offset((uint32_t)(e * eye_w + x0 + x), (uint32_t)(y0 + y), buffer_width);
    }
    SwanStationPS5_log("vr: screen %d degrees wide at %.0f m: left eye %dx%d at (%d, %d), right eye %dx%d at (%d, %d) "
                       "of %dx%d (fov out %.2f in %.2f up %.2f down %.2f)",
                       (int)kSizeDegrees[size & 3], kDistanceMetres[distance % 3], screens[0].w, screens[0].h,
                       screens[0].x0, screens[0].y0, screens[1].w, screens[1].h, screens[1].x0, screens[1].y0, eye_w,
                       eye_h, fov.out, fov.in, fov.top, fov.bottom);
    geometry_size = size;
    geometry_distance = distance;
    ++geometry_version;
    return true;
}

void build_lut(int colour)
{
    const uint32_t c = STEREO_COLOURS[colour >= 0 && colour < STEREO_COLOUR_COUNT ? colour : 0];
    const uint32_t r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
    for (uint32_t i = 0; i < 256; ++i)
        lut[i] = hmd2::pixel((uint8_t)((r * i + 127) / 255), (uint8_t)((g * i + 127) / 255), (uint8_t)((b * i + 127) / 255));
    lut_colour = colour;
}

void draw(const hmd2::EyeBuffer &buffer)
{
    const int at = buffer.index >= 0 && buffer.index < 4 ? buffer.index : 0;
    Drawn &d = drawn[at];
    if (d.version != geometry_version)
    {
        /* a new geometry: the whole buffer black first (every pixel's value the same, so a plain fill is right in the
         * tiled layout) */
        const uint32_t black = hmd2::pixel(0, 0, 0);
        uint32_t *words = (uint32_t *)buffer.pixels;
        const size_t n = hmd2::image_bytes() / 4;
        for (size_t i = 0; i < n; ++i)
            words[i] = black;
        d.version = geometry_version;
        d.serial = ~0u;
    }
    if (d.serial == eye_serial && d.colour == lut_colour)
        return;
    const uint32_t idle = hmd2::pixel(28, 0, 0); /* no game: the screen dimly lit, so it's seen where it is */
    for (int e = 0; e < 2; ++e)
    {
        const Screen &s = screens[e];
        const uint8_t *eye = e == 0 ? eye_left : eye_right;
        for (int y = 0; y < s.h; ++y)
        {
            const uint32_t *off = &s.offset[(size_t)y * s.w];
            const uint8_t *row = &eye[(size_t)s.src_y[y] * STEREO_EYE_W];
            if (eye_serial)
                for (int x = 0; x < s.w; ++x)
                    *(uint32_t *)(buffer.pixels + off[x]) = lut[row[s.src_x[x]]];
            else
                for (int x = 0; x < s.w; ++x)
                    *(uint32_t *)(buffer.pixels + off[x]) = idle;
        }
    }
    d.serial = eye_serial;
    d.colour = lut_colour;
}

void end_session(VrState next)
{
    hmd2::shutdown();
    for (Screen &s : screens)
        s.free_all();
    for (Drawn &d : drawn)
        d = Drawn();
    geometry_size = geometry_distance = -1;
    state = next;
    SwanStationPS5_log("vr: session ended (%s)", next == VR_OFF ? "turned off" : "headset gone");
}

void *run(void *)
{
    hmd2::set_logger(hmd2_log);
    SwanStationPS5_log("vr: system modules loaded at start: libSceHmd2 0x%08x, libSceVrTracker2 0x%08x", (unsigned)preload_rc[0],
                       (unsigned)preload_rc[1]);
    bool session = false, probed = false, unsupported = false;
    uint64_t next_probe = 0, next_status = 0;
    int failures = 0;
    while (!stop_thread)
    {
        if (!want_on)
        {
            if (session)
                end_session(VR_OFF);
            session = false;
            probed = unsupported = false;
            state = VR_OFF;
            usleep(200000);
            continue;
        }
        if (!session)
        {
            const uint64_t now = now_us();
            if (unsupported || now < next_probe)
            {
                usleep(200000);
                continue;
            }
            next_probe = now + kProbeUs;
            if (probed && !hmd2::headset_ready())
                continue; /* still none: the cheap probe, no session opened */
            probed = true;
            if (!hmd2::init(hmd2::Config()))
            {
                const hmd2::Error error = hmd2::error();
                unsupported = error.missing_table_library != nullptr;
                SwanStationPS5_log("vr: no headset session (%s, rc 0x%08x)%s", error.step ? error.step : "?",
                                   (unsigned)error.rc, unsupported ? ": this firmware's VR libraries aren't known" : "");
                hmd2::shutdown();
                state = unsupported ? VR_UNSUPPORTED : VR_LOOKING;
                continue;
            }
            session = true;
            failures = 0;
            next_status = now_us() + kStatusUs;
            state = VR_ON;
            SwanStationPS5_log("vr: session open: eye %dx%d, %d buffers, %d Hz, firmware table %d", hmd2::eye_size(),
                               hmd2::eye_height(), hmd2::buffer_count(), hmd2::refresh_hz(), hmd2::firmware_table());
            continue;
        }

        /* a frame */
        if (!hmd2::wait_slot() || !hmd2::begin_frame())
        {
            if (++failures > 120)
            {
                end_session(VR_LOOKING);
                session = false;
            }
            continue;
        }
        failures = 0;
        hmd2::EyeBuffer buffer = hmd2::acquire();
        const int size = want_size, distance = want_distance, colour = want_colour;
        if (buffer.pixels && (size != geometry_size || distance != geometry_distance) &&
            !build_geometry(size, distance, buffer.width))
            buffer.pixels = nullptr; /* (out of memory: the frame goes as it was) */
        if (buffer.pixels)
        {
            if (colour != lut_colour)
                build_lut(colour);
            eye_serial = stereo_copy_eyes(eye_left, eye_right, eye_serial);
            draw(buffer);
        }
        hmd2::submit();

        const uint64_t now = now_us();
        if (now >= next_status)
        {
            next_status = now + kStatusUs;
            uint32_t status = 0;
            if (hmd2::device_status(status) && !hmd2::headset_on(status))
            {
                end_session(VR_LOOKING);
                session = false;
                next_probe = now + kProbeUs;
            }
        }
    }
    if (session)
        end_session(VR_OFF);
    return nullptr;
}

} // namespace

extern "C" void vr_configure(bool enabled, int size, int distance, int colour)
{
    want_size = size < 0 ? 0 : size > 3 ? 3 : size;
    want_distance = distance < 0 ? 0 : distance > 2 ? 2 : distance;
    want_colour = colour;
    want_on = enabled;
    if (enabled && !thread_started)
    {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 512 * 1024);
        thread_started = pthread_create(&thread, &attr, run, nullptr) == 0;
        pthread_attr_destroy(&attr);
        SwanStationPS5_log("vr: %s", thread_started ? "headset thread started" : "the headset thread couldn't start");
    }
}

extern "C" void vr_preload(void)
{
    preload_rc[0] = sceSysmoduleLoadModule(0x12a); /* libSceHmd2 (hmd2.cpp, kSysmoduleHmd2) */
    preload_rc[1] = sceSysmoduleLoadModule(0x12b); /* libSceVrTracker2 */
}

extern "C" VrState vr_state(void)
{
    return (VrState)state.load();
}

extern "C" void vr_shutdown(void)
{
    if (!thread_started)
        return;
    want_on = false;
    stop_thread = true;
    pthread_join(thread, nullptr);
    thread_started = false;
}

#endif /* STATION_VR */
