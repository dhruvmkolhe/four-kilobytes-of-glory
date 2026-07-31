/*
 * display.h — SDL2 display context and rendering API
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "chip8.h"

#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

/* -------------------------------------------------------------------------
 * Display context — holds SDL window, renderer, and audio state.
 * ---------------------------------------------------------------------- */
typedef struct {
    SDL_Window   *window;
    SDL_Renderer *renderer;

    /* Audio */
    SDL_AudioDeviceID audio_dev;
    SDL_AudioSpec     audio_spec;
    int16_t          *beep_buf;      /* one-period square wave buffer        */
    int               beep_samples;  /* samples per period                   */
    bool              audio_enabled;

    /*
     * Persistence buffer — anti-flicker technique.
     * When a pixel is turned OFF by an XOR erase, we keep rendering it
     * white for DISPLAY_PERSIST_FRAMES more frames before going black.
     * This hides the blank frame between erase and redraw that causes
     * the visible paddle/sprite flicker inherent to CHIP-8's XOR model.
     */
    uint8_t  persist[CHIP8_DISPLAY_W * CHIP8_DISPLAY_H];

    bool initialized;
} DisplayContext;

/* -------------------------------------------------------------------------
 * Public API
 * ---------------------------------------------------------------------- */

/* Create SDL window and renderer. Returns false on failure. */
bool display_init(DisplayContext *ctx);

/* Render the 64×32 CHIP-8 display grid at 10× scale. */
void display_render(DisplayContext *ctx, const Chip8 *chip);

/* Queue / clear audio beep based on sound_timer value. */
void display_beep(DisplayContext *ctx, uint8_t sound_timer);

/* Release all SDL resources. */
void display_destroy(DisplayContext *ctx);

#endif /* DISPLAY_H */
