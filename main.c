/*
 * main.c — CHIP-8 emulator entry point
 *
 * Usage:
 *   ./chip8 [--debug] <rom_path>
 *
 * Main loop:
 *   - Parses arguments and loads ROM
 *   - Initialises SDL display
 *   - Runs fetch-decode-execute loop at ~700 opcodes/sec
 *   - Ticks timers at 60 Hz
 *   - Handles SDL input events
 *   - Runs debugger hooks when --debug is passed
 */

#include "chip8.h"
#include "display.h"
#include "input.h"
#include "debugger.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/* -------------------------------------------------------------------------
 * Timing constants
 * ---------------------------------------------------------------------- */
/* Timing strategy:
 *   - Frame rate: 60 Hz  (one SDL frame every ~16 ms)
 *   - Opcodes per frame: 20  → ~1200 op/s
 *
 * Running more opcodes per frame is the standard anti-flicker technique:
 * CHIP-8 games erase a sprite then immediately redraw it at a new position.
 * If erase and redraw both happen before the next SDL_RenderPresent, the
 * intermediate blank frame is never shown → no visible flicker.
 *
 * Timers still decrement once per frame, keeping them at exactly 60 Hz.
 */
#define TARGET_FPS         60
#define OPCODES_PER_FRAME  20        /* ~1200 op/s — reduces flicker      */
#define FRAME_MS           (1000 / TARGET_FPS)   /* ~16 ms per frame      */

/* -------------------------------------------------------------------------
 * print_usage
 * ---------------------------------------------------------------------- */
static void print_usage(const char *prog)
{
    fprintf(stderr,
            "Usage: %s [--debug] <rom_path>\n"
            "\n"
            "  --debug   Launch with integrated opcode-level debugger\n"
            "\n"
            "Debugger commands:\n"
            "  [Enter]        — single-step one opcode\n"
            "  c              — continue free-running\n"
            "  b 0xADDR       — set breakpoint at address\n"
            "  bd 0xADDR      — delete breakpoint\n"
            "  bl             — list all breakpoints\n"
            "  m 0xADDR N     — dump N bytes of memory at address\n"
            "  w VN           — watch register VN (e.g. w VF)\n"
            "  r              — print register dump\n"
            "  q              — quit\n",
            prog);
}

/* -------------------------------------------------------------------------
 * main
 * ---------------------------------------------------------------------- */
int main(int argc, char *argv[])
{
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    /* --- Parse arguments ------------------------------------------------ */
    bool        debug_mode = false;
    const char *rom_path   = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--debug") == 0) {
            debug_mode = true;
        } else if (argv[i][0] != '-') {
            rom_path = argv[i];
        } else {
            fprintf(stderr, "[ERROR] Unknown argument: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (!rom_path) {
        fprintf(stderr, "[ERROR] No ROM path specified.\n");
        print_usage(argv[0]);
        return 1;
    }

    /* --- Initialise CHIP-8 core ----------------------------------------- */
    Chip8 chip;
    chip8_init(&chip);

    if (!chip8_load_rom(&chip, rom_path)) {
        return 1;
    }

    /* --- Initialise debugger -------------------------------------------- */
    Debugger dbg;
    dbg_init(&dbg, debug_mode);

    if (debug_mode) {
        printf("╔══════════════════════════════════════════╗\n");
        printf("║      CHIP-8 Debugger Active              ║\n");
        printf("║  ROM: %-35s ║\n", rom_path);
        printf("╚══════════════════════════════════════════╝\n");
        printf("Commands: [Enter]=step  c=run  b=break  m=mem  w=watch  r=regs  q=quit\n\n");
    }

    /* --- Initialise SDL display ----------------------------------------- */
    DisplayContext disp;
    if (!display_init(&disp)) {
        return 1;
    }

    /* --- Main emulation loop -------------------------------------------- */
    uint32_t last_timer_tick  = SDL_GetTicks();
    uint32_t last_frame_start = SDL_GetTicks();

    while (chip.running) {
        uint32_t frame_start = SDL_GetTicks();

        /* --- SDL event polling ------------------------------------------ */
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (!input_handle_key(&chip, &event)) {
                /* Escape or window close */
                goto done;
            }
        }

        /* --- Execute opcodes for this frame ----------------------------- */
        for (int op = 0; op < OPCODES_PER_FRAME && chip.running; op++) {
            if (chip.halted) break;

            /* Debugger pre-step hook (disassembly, breakpoints, step mode) */
            dbg_pre_step(&dbg, &chip);
            if (!chip.running) break;

            /* Snapshot register state for watch detection */
            uint8_t prev_regs[CHIP8_NUM_REGS];
            memcpy(prev_regs, chip.V, sizeof(prev_regs));
            memcpy(dbg.watch_prev, chip.V, sizeof(chip.V));

            /* Execute one opcode */
            uint16_t executed = chip8_step(&chip);

            /* Debugger post-step hook (watched register diff) */
            if (executed != 0)
                dbg_post_step(&dbg, &chip, executed);

            (void)prev_regs;
        }

        /* --- Timer tick at 60 Hz ---------------------------------------- */
        uint32_t now = SDL_GetTicks();
        if (now - last_timer_tick >= (uint32_t)FRAME_MS) {
            chip8_tick_timers(&chip);
            last_timer_tick = now;

            /* Audio feedback */
            display_beep(&disp, chip.sound_timer);
        }

        /* --- Render every frame so persistence counters always tick ------ */
        display_render(&disp, &chip);
        chip.draw_flag = false;

        /* --- Frame rate cap --------------------------------------------- */
        uint32_t elapsed = SDL_GetTicks() - frame_start;
        if (elapsed < FRAME_MS) {
            SDL_Delay(FRAME_MS - elapsed);
        }

        last_frame_start = frame_start;
        (void)last_frame_start;
    }

done:
    display_destroy(&disp);
    printf("\nCHIP-8 emulator exited cleanly.\n");
    return 0;
}
