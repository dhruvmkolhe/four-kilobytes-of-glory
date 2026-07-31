/*
 * chip8.h — CHIP-8 emulator core definitions
 *
 * Struct definitions, constants, and public function declarations for
 * the CPU, memory, timers, display, and input subsystems.
 */

#ifndef CHIP8_H
#define CHIP8_H

#include <stdint.h>
#include <stdbool.h>

/* -------------------------------------------------------------------------
 * Constants
 * ---------------------------------------------------------------------- */

#define CHIP8_MEM_SIZE      4096
#define CHIP8_ROM_START     0x200
#define CHIP8_FONT_START    0x050
#define CHIP8_FONT_SIZE     80        /* 16 sprites × 5 bytes each           */
#define CHIP8_STACK_DEPTH   16
#define CHIP8_NUM_REGS      16
#define CHIP8_NUM_KEYS      16
#define CHIP8_DISPLAY_W     64
#define CHIP8_DISPLAY_H     32
#define CHIP8_MAX_ROM_SIZE  (CHIP8_MEM_SIZE - CHIP8_ROM_START) /* 3584 bytes */

#define CHIP8_OPCODES_PER_SEC  700
#define CHIP8_TIMER_HZ         60

/* -------------------------------------------------------------------------
 * CHIP-8 core state
 * ---------------------------------------------------------------------- */

typedef struct {
    /* --- Memory --------------------------------------------------------- */
    uint8_t  mem[CHIP8_MEM_SIZE];

    /* --- CPU registers -------------------------------------------------- */
    uint8_t  V[CHIP8_NUM_REGS];   /* V0–VF general-purpose registers        */
    uint16_t I;                    /* Index register                         */
    uint16_t PC;                   /* Program counter                        */

    /* --- Stack ---------------------------------------------------------- */
    uint16_t stack[CHIP8_STACK_DEPTH];
    uint8_t  SP;                   /* Stack pointer (index of *next* free)   */

    /* --- Timers --------------------------------------------------------- */
    uint8_t  delay_timer;
    uint8_t  sound_timer;

    /* --- Display -------------------------------------------------------- */
    /* 1 = pixel ON, 0 = pixel OFF */
    uint8_t  display[CHIP8_DISPLAY_W * CHIP8_DISPLAY_H];
    bool     draw_flag;            /* Set when display needs redraw          */

    /* --- Input ---------------------------------------------------------- */
    uint8_t  keys[CHIP8_NUM_KEYS]; /* 1 = pressed, 0 = released             */

    /* --- Misc ----------------------------------------------------------- */
    bool     running;              /* False → request clean exit             */
    bool     halted;               /* True → unrecoverable error             */

    /* Fx0A wait-for-key state */
    bool     waiting_for_key;
    uint8_t  key_dest_reg;         /* Register that receives the key value  */
} Chip8;

/* -------------------------------------------------------------------------
 * Public API
 * ---------------------------------------------------------------------- */

/* Initialise emulator state (zero memory, load fontset, set PC=0x200) */
void chip8_init(Chip8 *c);

/* Load a ROM from a file path into memory at 0x200.
 * Returns true on success, false on failure (prints its own errors). */
bool chip8_load_rom(Chip8 *c, const char *path);

/* Fetch, decode, and execute one opcode.
 * Returns the raw 16-bit opcode that was executed (for the debugger). */
uint16_t chip8_step(Chip8 *c);

/* Decrement delay and sound timers by 1 (call at 60 Hz). */
void chip8_tick_timers(Chip8 *c);

/* Produce a human-readable disassembly string for an opcode.
 * buf must be at least 64 bytes. */
void chip8_disassemble(uint16_t opcode, uint16_t pc, char *buf, int bufsz);

/* -------------------------------------------------------------------------
 * Fontset (defined in chip8.c, declared here for display.c use)
 * ---------------------------------------------------------------------- */
extern const uint8_t chip8_fontset[CHIP8_FONT_SIZE];

#endif /* CHIP8_H */
