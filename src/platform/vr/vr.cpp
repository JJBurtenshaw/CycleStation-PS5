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
#include "../vk/vk_present.h"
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
constexpr uint32_t kEyeSize = 2048; /* each eye's buffer, square (the panel is about 2000 a side): the Virtual Boy's 384
                                     * columns take about 700 at Medium, so none is lost and the scaling stays even */
constexpr int kMirrorMax = 960 * 540;  /* the interface's picture (vk_mirror.inc) */

std::atomic<bool> want_on{false}, want_ui{false}, want_follow{false}, stop_thread{false};
std::atomic<unsigned> recentre_asked{0}; /* vr_recentre's count */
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

/* What the screen shows: the game, each eye its own picture (the Virtual Boy's 12:7), or the interface, the TV's
 * picture flat, the same for both eyes (16:9) */
enum Mode
{
    MODE_GAME = 0,
    MODE_UI = 1
};

/* One axis of the scaling: for each pixel of the screen, the two source pixels it lies between and how far towards
 * the second (0..256). "Sharp bilinear": magnified, each source pixel stays a flat square and only the line between two
 * is blended (over one screen pixel), so every column and row comes out the same width; shrunk, plain bilinear. */
struct Taps
{
    uint16_t *i0 = nullptr, *i1 = nullptr, *w = nullptr;
    void free_all()
    {
        free(i0), free(i1), free(w);
        i0 = i1 = w = nullptr;
    }
    bool build(int dst, int src)
    {
        free_all();
        i0 = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        i1 = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        w = (uint16_t *)malloc(sizeof(uint16_t) * dst);
        if (!i0 || !i1 || !w)
            return false;
        const float scale = (float)dst / (float)src;
        for (int x = 0; x < dst; ++x)
        {
            const float c = ((float)x + 0.5f) / scale - 0.5f;
            int a = (int)floorf(c);
            float f = c - (float)a;
            if (scale > 1.0f)
                f = fminf(fmaxf((f - 0.5f) * scale + 0.5f, 0.0f), 1.0f);
            if (a < 0)
                a = 0, f = 0.0f;
            if (a >= src - 1)
                a = src - 1, f = 0.0f;
            i0[x] = (uint16_t)a;
            i1[x] = (uint16_t)(a + 1 < src ? a + 1 : a);
            w[x] = (uint16_t)lroundf(f * 256.0f);
        }
        return true;
    }
};

/* the screen in the eye buffer: both eyes' the same size, each at its own place; each pixel's byte offset there */
struct Screen
{
    int x0 = 0, y0 = 0;
    uint32_t *offset = nullptr;
};

Screen screens[2];
int screen_w, screen_h;
Taps taps_x, taps_y;
int geometry_size = -1, geometry_distance = -1, geometry_mode = -1;
unsigned geometry_version;
uint32_t *scratch[2]; /* the screen's pixels, ready to copy: each eye's (the interface: both use the first) */

/* per eye buffer: what was last drawn into it */
struct Drawn
{
    unsigned version = ~0u;
    uint32_t serial = ~0u;
};
Drawn drawn[4];

uint8_t eye_left[STEREO_EYE_W * STEREO_EYE_H], eye_right[STEREO_EYE_W * STEREO_EYE_H];
uint8_t *mirror; /* the interface's picture, RGBA */
int mirror_w, mirror_h;
uint32_t eye_serial, mirror_serial; /* 0: none (the game's eyes, the interface's picture) */
uint32_t content_serial = 1;           /* what scratch holds: changes with either, the colour or the mode */
bool render_due = true;                /* scratch to be drawn whatever came (a new geometry) */
uint32_t lut[256];
int lut_colour = -1;

void free_geometry()
{
    for (int e = 0; e < 2; ++e)
    {
        free(screens[e].offset);
        screens[e].offset = nullptr;
        free(scratch[e]);
        scratch[e] = nullptr;
    }
    taps_x.free_all();
    taps_y.free_all();
    screen_w = screen_h = 0;
}

bool build_geometry(int mode, int size, int distance, uint32_t buffer_width)
{
    free_geometry();
    const int eye_w = hmd2::eye_size(), eye_h = hmd2::eye_height();
    hmd2::Fov fov = hmd2::field_of_view();
    if (!(fov.out > 0.1f && fov.in > 0.1f && fov.top > 0.1f && fov.bottom > 0.1f))
        fov = {1.2f, 1.2f, 1.2f, 1.2f}; /* (a headset that gave none: a plain 100 degrees) */
    const int src_w = mode == MODE_UI ? 16 : STEREO_EYE_W, src_h = mode == MODE_UI ? 9 : STEREO_EYE_H;
    const float half_w = tanf(kSizeDegrees[size & 3] * 3.14159265f / 360.0f);
    const float half_h = half_w * (float)src_h / (float)src_w;
    const float centre = kHalfIpd / kDistanceMetres[distance % 3];
    /* the same size for both eyes (their tangents' spans can differ a little: the narrower's) */
    const float px_x = fminf(eye_w / (fov.out + fov.in), eye_w / (fov.in + fov.out));
    screen_w = (int)lroundf(2.0f * half_w * px_x);
    screen_h = (int)lroundf(2.0f * half_h * eye_h / (fov.top + fov.bottom));
    if (screen_w > eye_w)
        screen_w = eye_w;
    if (screen_h > eye_h)
        screen_h = eye_h;
    if (screen_w < 16 || screen_h < 16)
        return false;
    for (int e = 0; e < 2; ++e)
    {
        Screen &s = screens[e];
        /* the left eye's left is its outer side, the right eye's its inner; the screen's middle to the nose's side by
         * half the eyes' distance at the chosen distance */
        const float left = e == 0 ? fov.out : fov.in, right = e == 0 ? fov.in : fov.out;
        const float c = e == 0 ? centre : -centre;
        int x0 = (int)lroundf((c + left) / (left + right) * eye_w) - screen_w / 2;
        int y0 = (int)lroundf(fov.top / (fov.top + fov.bottom) * eye_h) - screen_h / 2;
        x0 = x0 < 0 ? 0 : x0 + screen_w > eye_w ? eye_w - screen_w : x0;
        y0 = y0 < 0 ? 0 : y0 + screen_h > eye_h ? eye_h - screen_h : y0;
        s.x0 = x0, s.y0 = y0;
        s.offset = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)screen_w * screen_h);
        scratch[e] = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)screen_w * screen_h);
        if (!s.offset || !scratch[e])
            return false;
        for (int y = 0; y < screen_h; ++y)
            for (int x = 0; x < screen_w; ++x)
                s.offset[(size_t)y * screen_w + x] =
                    (uint32_t)hmd2::pixel_offset((uint32_t)(e * eye_w + x0 + x), (uint32_t)(y0 + y), buffer_width);
    }
    SwanStationPS5_log("vr: %s screen %d degrees wide at %.0f m: %dx%d, the left eye's at (%d, %d), the right's at "
                       "(%d, %d), in %dx%d (fov out %.2f in %.2f up %.2f down %.2f)",
                       mode == MODE_UI ? "interface" : "game", (int)kSizeDegrees[size & 3],
                       kDistanceMetres[distance % 3], screen_w, screen_h, screens[0].x0, screens[0].y0, screens[1].x0,
                       screens[1].y0, eye_w, eye_h, fov.out, fov.in, fov.top, fov.bottom);
    geometry_mode = mode;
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

/* the game's eyes into the scratch pictures: each scaled (sharp bilinear), in the LEDs' colour; no game: the screen
 * dimly lit, so it's seen where it is */
void render_game()
{
    if (!taps_x.build(screen_w, STEREO_EYE_W) || !taps_y.build(screen_h, STEREO_EYE_H))
        return;
    for (int e = 0; e < 2; ++e)
    {
        uint32_t *out = scratch[e];
        if (!eye_serial)
        {
            const uint32_t idle = hmd2::pixel(28, 0, 0);
            for (size_t i = 0; i < (size_t)screen_w * screen_h; ++i)
                out[i] = idle;
            continue;
        }
        const uint8_t *eye = e == 0 ? eye_left : eye_right;
        for (int y = 0; y < screen_h; ++y)
        {
            const uint8_t *r0 = &eye[(size_t)taps_y.i0[y] * STEREO_EYE_W], *r1 = &eye[(size_t)taps_y.i1[y] * STEREO_EYE_W];
            const uint32_t wy = taps_y.w[y];
            uint32_t *o = &out[(size_t)y * screen_w];
            for (int x = 0; x < screen_w; ++x)
            {
                const uint32_t a = taps_x.i0[x], b = taps_x.i1[x], wx = taps_x.w[x];
                const uint32_t top = r0[a] * (256 - wx) + r0[b] * wx, bottom = r1[a] * (256 - wx) + r1[b] * wx;
                o[x] = lut[(top * (256 - wy) + bottom * wy + 32768) >> 16];
            }
        }
    }
}

/* the interface's picture into the first scratch picture (both eyes show it), scaled bilinear */
void render_ui()
{
    if (!mirror_serial || !mirror_w || !mirror_h)
    {
        const uint32_t idle = hmd2::pixel(28, 0, 0);
        for (size_t i = 0; i < (size_t)screen_w * screen_h; ++i)
            scratch[0][i] = idle;
        return;
    }
    if (!taps_x.build(screen_w, mirror_w) || !taps_y.build(screen_h, mirror_h))
        return;
    for (int y = 0; y < screen_h; ++y)
    {
        const uint8_t *r0 = &mirror[(size_t)taps_y.i0[y] * mirror_w * 4], *r1 = &mirror[(size_t)taps_y.i1[y] * mirror_w * 4];
        const uint32_t wy = taps_y.w[y];
        uint32_t *o = &scratch[0][(size_t)y * screen_w];
        for (int x = 0; x < screen_w; ++x)
        {
            const uint32_t a = taps_x.i0[x] * 4u, b = taps_x.i1[x] * 4u, wx = taps_x.w[x];
            uint8_t rgb[3];
            for (int c = 0; c < 3; ++c)
            {
                const uint32_t top = r0[a + c] * (256 - wx) + r0[b + c] * wx, bottom = r1[a + c] * (256 - wx) + r1[b + c] * wx;
                rgb[c] = (uint8_t)((top * (256 - wy) + bottom * wy + 32768) >> 16);
            }
            o[x] = hmd2::pixel(rgb[0], rgb[1], rgb[2]);
        }
    }
}

void draw(const hmd2::EyeBuffer &buffer, int mode)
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
    if (d.serial == content_serial)
        return;
    for (int e = 0; e < 2; ++e)
    {
        const uint32_t *src = scratch[mode == MODE_UI ? 0 : e], *off = screens[e].offset;
        const size_t n = (size_t)screen_w * screen_h;
        for (size_t i = 0; i < n; ++i)
            *(uint32_t *)(buffer.pixels + off[i]) = src[i];
    }
    d.serial = content_serial;
}

/* The screen's place in the room: where the head was, facing as it faced, level (its heading kept, its tilt and roll
 * left out, so the screen stands upright). Each frame is submitted as drawn from it (hmd2::set_frame_pose), and
 * reprojection turns the picture by however far the head has moved since: the screen stays put, and each eye keeps
 * its own picture, so the depth is the game's as before. */
hmd2::Pose anchor;
bool have_anchor, recentre_due = true;
unsigned recentre_seen;

hmd2::Pose level(const hmd2::Pose &head)
{
    const float x = head.quat[0], y = head.quat[1], z = head.quat[2], w = head.quat[3];
    /* forward = R * (0, 0, -1); a turn of t about the vertical axis sends it to (-sin t, 0, -cos t) */
    const float fx = -2.0f * (x * z + y * w), fz = -(1.0f - 2.0f * (x * x + y * y));
    const float t = atan2f(-fx, -fz);
    hmd2::Pose out = head;
    out.quat[0] = 0.0f, out.quat[1] = sinf(t * 0.5f), out.quat[2] = 0.0f, out.quat[3] = cosf(t * 0.5f);
    return out;
}

void place_screen()
{
    const unsigned asked = recentre_asked;
    if (asked != recentre_seen)
        recentre_seen = asked, recentre_due = true;
    if (want_follow)
    {
        recentre_due = true; /* fixed again later: in front of wherever the head is then */
        return;
    }
    const hmd2::Pose head = hmd2::predicted_pose();
    if (recentre_due && head.tracked)
    {
        anchor = level(head);
        have_anchor = true;
        recentre_due = false;
        SwanStationPS5_log("vr: screen placed at (%.2f, %.2f, %.2f), facing %.0f degrees", anchor.pos[0], anchor.pos[1],
                           anchor.pos[2], 2.0f * atan2f(anchor.quat[1], anchor.quat[3]) * 57.29578f);
    }
    if (have_anchor)
        hmd2::set_frame_pose(anchor);
}

void end_session(VrState next)
{
    hmd2::shutdown();
    free_geometry();
    for (Drawn &d : drawn)
        d = Drawn();
    geometry_size = geometry_distance = geometry_mode = -1;
    have_anchor = false;
    recentre_due = true; /* the next session's screen in front of the head as it starts */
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
            hmd2::Config config;
            config.eye_size = kEyeSize;
            if (!hmd2::init(config))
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
        place_screen();
        hmd2::EyeBuffer buffer = hmd2::acquire();
        const int mode = want_ui ? MODE_UI : MODE_GAME;
        const int size = want_size, distance = want_distance, colour = want_colour;
        if (buffer.pixels && (mode != geometry_mode || size != geometry_size || distance != geometry_distance))
        {
            if (build_geometry(mode, size, distance, buffer.width))
                render_due = true; /* drawn again from the start */
            else
            {
                free_geometry();
                geometry_mode = -1;
                buffer.pixels = nullptr; /* (out of memory: the frame goes as it was) */
            }
        }
        if (buffer.pixels)
        {
            bool changed = false;
            if (mode == MODE_GAME)
            {
                if (colour != lut_colour)
                    build_lut(colour), changed = true;
                const uint32_t was = eye_serial;
                eye_serial = stereo_copy_eyes(eye_left, eye_right, eye_serial);
                changed |= eye_serial != was || render_due;
                if (changed)
                    render_game();
            }
            else
            {
                if (!mirror)
                    mirror = (uint8_t *)malloc((size_t)kMirrorMax * 4);
                const uint32_t was = mirror_serial;
                if (mirror)
                    mirror_serial = vkp_mirror_copy(mirror, &mirror_w, &mirror_h, mirror_serial);
                if (mirror_w * mirror_h > kMirrorMax)
                    mirror_serial = 0;
                changed = mirror_serial != was || render_due;
                if (changed)
                    render_ui();
            }
            render_due = false;
            if (changed && ++content_serial == ~0u)
                content_serial = 2;
            draw(buffer, mode);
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

extern "C" void vr_recentre(void)
{
    ++recentre_asked;
}

extern "C" void vr_configure(bool enabled, int size, int distance, int colour, bool interface, bool follow)
{
    want_ui = interface;
    want_follow = follow;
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
