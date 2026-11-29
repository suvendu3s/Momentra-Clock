#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "clock_render.h"

#define CLOCK_ANIM_SCENE_COUNT 5
#define CLOCK_CUSTOM_GIF_MAX_FRAMES 24

typedef enum {
    CLOCK_ANIM_FIREWORKS = 0,
    CLOCK_ANIM_EQUALIZER = 1,
    CLOCK_ANIM_PACMAN = 2,
    CLOCK_ANIM_MATRIX = 3,
    CLOCK_ANIM_CUSTOM = 4,
} clock_anim_scene_t;

/** Packed custom 32x16 1-bit GIF animation persisted in NVS (~1.5 KiB max). */
typedef struct {
    uint8_t count; /**< 0 when unset, otherwise 1..CLOCK_CUSTOM_GIF_MAX_FRAMES. */
    uint8_t fps;   /**< Playback frame rate, 1..25 FPS. */
    clock_frame_t frames[CLOCK_CUSTOM_GIF_MAX_FRAMES];
} clock_custom_gif_t;

/** Render a full 32x16 animated GIF scene (Fireworks, Equalizer, Pac-Man, Matrix, Custom). */
void clock_anim_render_scene(clock_frame_t *frame, unsigned scene, uint64_t time_ms,
                             const clock_custom_gif_t *custom);

/** Overlay subtle music equalizer bars/sparks while interesting-time audio plays. */
void clock_anim_render_magic_overlay(clock_frame_t *frame, uint64_t time_ms, bool tall_font);
