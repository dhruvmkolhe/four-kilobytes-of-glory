/*
 * display.c — SDL2 display rendering for the CHIP-8 emulator
 *
 * Creates a 640×320 window (10× scale of the 64×32 CHIP-8 grid).
 * Each CHIP-8 pixel is rendered as a 10×10 SDL_Rect.
 * ON pixels → white (0xFFFFFF), OFF pixels → black (0x000000).
 */

#include "display.h"
#include "chip8.h"

#include <stdio.h>
#include <string.h>

/* Scale factor: one CHIP-8 pixel → SCALE×SCALE window pixels */
#define DISPLAY_SCALE 10

/* -------------------------------------------------------------------------
 * display_init — create SDL window + renderer.
 * Returns true on success.
 * ---------------------------------------------------------------------- */
bool display_init(DisplayContext *ctx)
{
    memset(ctx, 0, sizeof(DisplayContext));

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[ERROR] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    ctx->window = SDL_CreateWindow(
        "CHIP-8 Emulator",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        CHIP8_DISPLAY_W * DISPLAY_SCALE,
        CHIP8_DISPLAY_H * DISPLAY_SCALE,
        SDL_WINDOW_SHOWN);

    if (!ctx->window) {
        fprintf(stderr, "[ERROR] SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    ctx->renderer = SDL_CreateRenderer(
        ctx->window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (!ctx->renderer) {
        fprintf(stderr, "[ERROR] SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(ctx->window);
        return false;
    }

    SDL_RenderSetLogicalSize(ctx->renderer,
                             CHIP8_DISPLAY_W * DISPLAY_SCALE,
                             CHIP8_DISPLAY_H * DISPLAY_SCALE);

    /* ------------------------------------------------------------------ *
     * Audio — simple square-wave beep via SDL_QueueAudio                 *
     * ------------------------------------------------------------------ */
    SDL_AudioSpec desired;
    memset(&desired, 0, sizeof(desired));
    desired.freq     = 44100;
    desired.format   = AUDIO_S16SYS;
    desired.channels = 1;
    desired.samples  = 512;
    desired.callback = NULL; /* push mode */

    ctx->audio_dev = SDL_OpenAudioDevice(NULL, 0, &desired, &ctx->audio_spec, 0);
    if (ctx->audio_dev == 0) {
        fprintf(stderr, "[WARN] SDL_OpenAudioDevice failed: %s — audio disabled\n",
                SDL_GetError());
        /* Non-fatal: continue without audio */
    } else {
        SDL_PauseAudioDevice(ctx->audio_dev, 0); /* start playing */
        ctx->audio_enabled = true;

        /* Pre-generate one period of a 440 Hz square wave at 44100 Hz.
         * We'll queue this repeatedly while sound_timer > 0.           */
        ctx->beep_samples = 44100 / 440; /* samples per cycle ≈ 100    */
        ctx->beep_buf     = (int16_t *)malloc(ctx->beep_samples * sizeof(int16_t));
        if (ctx->beep_buf) {
            for (int i = 0; i < ctx->beep_samples; i++) {
                ctx->beep_buf[i] = (i < ctx->beep_samples / 2) ? 3000 : -3000;
            }
        }
    }

    ctx->initialized = true;
    return true;
}

/* How many frames a pixel stays white after being XOR-erased.
 * 2 is the sweet spot: eliminates visible strobe without ghosting motion. */
#define DISPLAY_PERSIST_FRAMES 2

/* -------------------------------------------------------------------------
 * display_render — persistence-based renderer.
 *
 * For each pixel:
 *   ON  in chip->display  → render white, reset persist counter to max
 *   OFF in chip->display, persist > 0 → still render white, decrement counter
 *   OFF in chip->display, persist == 0 → render black
 *
 * This hides the one-frame gap between XOR-erase and XOR-redraw that is
 * responsible for the "strobing paddle" artifact in CHIP-8 games.
 * ---------------------------------------------------------------------- */
void display_render(DisplayContext *ctx, const Chip8 *chip)
{
    if (!ctx->initialized) return;

    /* Clear to black */
    SDL_SetRenderDrawColor(ctx->renderer, 0, 0, 0, 255);
    SDL_RenderClear(ctx->renderer);

    SDL_SetRenderDrawColor(ctx->renderer, 255, 255, 255, 255);

    for (int py = 0; py < CHIP8_DISPLAY_H; py++) {
        for (int px = 0; px < CHIP8_DISPLAY_W; px++) {
            int idx = py * CHIP8_DISPLAY_W + px;

            if (chip->display[idx]) {
                /* Pixel is ON — refresh persistence counter */
                ctx->persist[idx] = DISPLAY_PERSIST_FRAMES;
            } else if (ctx->persist[idx] > 0) {
                /* Pixel just turned OFF — keep it white a bit longer */
                ctx->persist[idx]--;
            }

            /* Render white if pixel is ON or still within persistence window */
            if (chip->display[idx] || ctx->persist[idx] > 0) {
                SDL_Rect rect = {
                    px * DISPLAY_SCALE,
                    py * DISPLAY_SCALE,
                    DISPLAY_SCALE,
                    DISPLAY_SCALE
                };
                SDL_RenderFillRect(ctx->renderer, &rect);
            }
        }
    }

    SDL_RenderPresent(ctx->renderer);
}

/* -------------------------------------------------------------------------
 * display_beep — queue audio if sound_timer > 0, drain queue otherwise.
 * ---------------------------------------------------------------------- */
void display_beep(DisplayContext *ctx, uint8_t sound_timer)
{
    if (!ctx->audio_enabled || !ctx->beep_buf) return;

    if (sound_timer > 0) {
        /* Keep the audio queue topped up (queue ≥ ~1 buffer of data).
         * SDL_QueueAudio is non-blocking.                               */
        uint32_t queued = SDL_GetQueuedAudioSize(ctx->audio_dev);
        uint32_t target = (uint32_t)(ctx->beep_samples * sizeof(int16_t) * 2);
        while (queued < target) {
            SDL_QueueAudio(ctx->audio_dev, ctx->beep_buf,
                           (uint32_t)(ctx->beep_samples * sizeof(int16_t)));
            queued += (uint32_t)(ctx->beep_samples * sizeof(int16_t));
        }
    } else {
        /* Drain any queued audio to stop playback */
        SDL_ClearQueuedAudio(ctx->audio_dev);
    }
}

/* -------------------------------------------------------------------------
 * display_destroy — release all SDL resources.
 * ---------------------------------------------------------------------- */
void display_destroy(DisplayContext *ctx)
{
    if (!ctx->initialized) return;

    if (ctx->audio_enabled) {
        SDL_ClearQueuedAudio(ctx->audio_dev);
        SDL_CloseAudioDevice(ctx->audio_dev);
        free(ctx->beep_buf);
        ctx->beep_buf = NULL;
    }

    if (ctx->renderer) SDL_DestroyRenderer(ctx->renderer);
    if (ctx->window)   SDL_DestroyWindow(ctx->window);
    SDL_Quit();

    ctx->initialized = false;
}
