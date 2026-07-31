/*
 * input.c — CHIP-8 keypad input handling
 *
 * Maps physical keyboard keys to the 16-key CHIP-8 hex keypad.
 *
 *   CHIP-8   →   Keyboard
 *   1 2 3 C       1 2 3 4
 *   4 5 6 D       Q W E R
 *   7 8 9 E       A S D F
 *   A 0 B F       Z X C V
 */

#include "input.h"
#include <SDL2/SDL.h>

/* -------------------------------------------------------------------------
 * input_sdl_to_chip8 — map SDL key code to CHIP-8 keypad index.
 * Returns -1 for unmapped keys.
 * ---------------------------------------------------------------------- */
int input_sdl_to_chip8(SDL_Keycode key)
{
    switch (key) {
    /* Row 1 */
    case SDLK_1: return 0x1;
    case SDLK_2: return 0x2;
    case SDLK_3: return 0x3;
    case SDLK_4: return 0xC;
    /* Row 2 */
    case SDLK_q: return 0x4;
    case SDLK_w: return 0x5;
    case SDLK_e: return 0x6;
    case SDLK_r: return 0xD;
    /* Row 3 */
    case SDLK_a: return 0x7;
    case SDLK_s: return 0x8;
    case SDLK_d: return 0x9;
    case SDLK_f: return 0xE;
    /* Row 4 */
    case SDLK_z: return 0xA;
    case SDLK_x: return 0x0;
    case SDLK_c: return 0xB;
    case SDLK_v: return 0xF;
    default:     return -1;
    }
}

/* -------------------------------------------------------------------------
 * input_handle_key — process one SDL event and update key state.
 * Returns false when the emulator should exit (Escape or SDL_QUIT).
 * ---------------------------------------------------------------------- */
bool input_handle_key(Chip8 *chip, const SDL_Event *event)
{
    if (event->type == SDL_QUIT) {
        chip->running = false;
        return false;
    }

    if (event->type == SDL_KEYDOWN) {
        if (event->key.keysym.sym == SDLK_ESCAPE) {
            chip->running = false;
            return false;
        }
        int k = input_sdl_to_chip8(event->key.keysym.sym);
        if (k >= 0) chip->keys[k] = 1;
    } else if (event->type == SDL_KEYUP) {
        int k = input_sdl_to_chip8(event->key.keysym.sym);
        if (k >= 0) chip->keys[k] = 0;
    }

    return true;
}
