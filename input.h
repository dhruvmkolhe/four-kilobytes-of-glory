/*
 * input.h — CHIP-8 keypad input mapping API
 */

#ifndef INPUT_H
#define INPUT_H

#include "chip8.h"
#include <SDL2/SDL.h>
#include <stdbool.h>

/* -------------------------------------------------------------------------
 * CHIP-8 Keypad layout:
 *
 *   CHIP-8   →   Keyboard
 *   1 2 3 C       1 2 3 4
 *   4 5 6 D       Q W E R
 *   7 8 9 E       A S D F
 *   A 0 B F       Z X C V
 *
 * ---------------------------------------------------------------------- */

/* Process one SDL_KeyboardEvent.
 * Updates chip->keys[].
 * Returns false if the user pressed the window-close key (Escape / window X).
 */
bool input_handle_key(Chip8 *chip, const SDL_Event *event);

/* Map an SDL_Keycode to a CHIP-8 key index (0x0–0xF).
 * Returns -1 if the key is not part of the CHIP-8 keypad. */
int input_sdl_to_chip8(SDL_Keycode key);

#endif /* INPUT_H */
