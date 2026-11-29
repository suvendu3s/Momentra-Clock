#include "clock_anim.h"

#include <string.h>

static inline void set_px(clock_frame_t *frame, int x, int y)
{
    if (x >= 0 && x < 32 && y >= 0 && y < 16) {
        frame->rows[y][x / 8] |= (uint8_t)(0x80U >> (x % 8));
    }
}

static void draw_sprite7(clock_frame_t *frame, const uint8_t rows[7], int x0, int y0)
{
    for (int r = 0; r < 7; ++r) {
        for (int c = 0; c < 7; ++c) {
            if (rows[r] & (0x40U >> c)) set_px(frame, x0 + c, y0 + r);
        }
    }
}

static void render_fireworks(clock_frame_t *frame, uint64_t time_ms)
{
    static const int8_t dx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    static const int8_t dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    unsigned tick = (unsigned)(time_ms / 70);
    for (int rocket = 0; rocket < 2; ++rocket) {
        unsigned phase = (tick + (unsigned)rocket * 11U) % 22U;
        int cx = rocket == 0 ? 9 : 22;
        int cy = rocket == 0 ? 5 : 6;
        if (phase < 7U) {
            int ry = 15 - (int)((phase * (unsigned)(15 - cy)) / 6U);
            set_px(frame, cx, ry);
            if (phase > 0) set_px(frame, cx, ry + 1);
        } else {
            int rad = (int)(phase - 7U);
            if (rad <= 7) {
                for (int i = 0; i < 8; ++i) {
                    set_px(frame, cx + (dx[i] * rad) / 2, cy + (dy[i] * rad) / 2);
                    if (rad > 2 && ((phase + (unsigned)i) & 1U)) {
                        set_px(frame, cx + (dx[i] * (rad - 1)) / 2, cy + (dy[i] * (rad - 1)) / 2);
                    }
                }
            }
        }
    }
}

static void render_equalizer(clock_frame_t *frame, uint64_t time_ms)
{
    unsigned step = (unsigned)(time_ms / 75);
    for (unsigned band = 0; band < 8; ++band) {
        unsigned wave = (step + band * 3U) % 24U;
        unsigned height = 2U + (wave < 12U ? wave : 24U - wave);
        if (height > 15U) height = 15U;
        int x0 = (int)(1U + band * 4U);
        for (int y = 15; y >= 16 - (int)height; --y) {
            set_px(frame, x0, y);
            set_px(frame, x0 + 1, y);
            set_px(frame, x0 + 2, y);
        }
    }
}

static void render_pacman(clock_frame_t *frame, uint64_t time_ms)
{
    static const uint8_t pac[2][7] = {
        {0x1c, 0x3e, 0x70, 0x60, 0x70, 0x3e, 0x1c}, /* Mouth open */
        {0x1c, 0x3e, 0x7f, 0x7f, 0x7f, 0x3e, 0x1c}, /* Mouth closed */
    };
    static const uint8_t ghost[7] = {0x1c, 0x3e, 0x55, 0x7f, 0x7f, 0x7f, 0x55};
    unsigned frame_idx = (unsigned)(time_ms / 90);
    int pac_x = (int)(frame_idx % 46U) - 7;
    int ghost_x = pac_x - 11;
    for (int dot_x = 3; dot_x < 32; dot_x += 5) {
        if (dot_x > pac_x + 4) {
            set_px(frame, dot_x, 8);
            set_px(frame, dot_x + 1, 8);
        }
    }
    draw_sprite7(frame, pac[(frame_idx >> 1) & 1U], pac_x, 5);
    draw_sprite7(frame, ghost, ghost_x, 5);
}

static void render_matrix(clock_frame_t *frame, uint64_t time_ms)
{
    unsigned tick = (unsigned)(time_ms / 80);
    for (unsigned col = 0; col < 32; col += 2) {
        unsigned speed = 1U + ((col * 7U + 3U) & 1U);
        int head = (int)((tick * speed + ((col * 13U + 5U) & 15U)) % 21U);
        for (int tail = 0; tail < 5; ++tail) {
            set_px(frame, (int)col, head - tail);
        }
    }
}

void clock_anim_render_scene(clock_frame_t *frame, unsigned scene, uint64_t time_ms,
                             const clock_custom_gif_t *custom)
{
    if (!frame) return;
    memset(frame, 0, sizeof(*frame));
    if (scene == CLOCK_ANIM_CUSTOM && custom && custom->count > 0 &&
        custom->count <= CLOCK_CUSTOM_GIF_MAX_FRAMES) {
        unsigned fps = custom->fps ? custom->fps : 8U;
        if (fps > 25U) fps = 25U;
        unsigned idx = (unsigned)(((time_ms * fps) / 1000U) % custom->count);
        *frame = custom->frames[idx];
        return;
    }
    switch (scene) {
        case CLOCK_ANIM_EQUALIZER: render_equalizer(frame, time_ms); break;
        case CLOCK_ANIM_PACMAN:    render_pacman(frame, time_ms); break;
        case CLOCK_ANIM_MATRIX:    render_matrix(frame, time_ms); break;
        default:                   render_fireworks(frame, time_ms); break;
    }
}

void clock_anim_render_magic_overlay(clock_frame_t *frame, uint64_t time_ms, bool tall_font)
{
    if (!frame) return;
    unsigned step = (unsigned)(time_ms / 85);
    if (tall_font) {
        int h = (int)(1U + (step % 7U));
        for (int dy = 0; dy < h; ++dy) {
            set_px(frame, 0, 15 - dy);
            set_px(frame, 31, 15 - dy);
        }
        if ((step & 2U) == 0) {
            set_px(frame, 0, 0);
            set_px(frame, 31, 0);
        }
        return;
    }
    for (unsigned band = 0; band < 8; ++band) {
        unsigned wave = (step + band * 3U) % 6U;
        unsigned bars = 1U + (wave < 3U ? wave : 6U - wave);
        int x0 = (int)(1U + band * 4U);
        for (unsigned dy = 0; dy < bars; ++dy) {
            set_px(frame, x0, 15 - (int)dy);
            set_px(frame, x0 + 1, 15 - (int)dy);
        }
    }
}
