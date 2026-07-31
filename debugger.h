/*
 * debugger.h — CHIP-8 integrated opcode-level debugger API
 *
 * Supports:
 *   - Step mode (pause after every opcode, Enter to step, 'c' to continue)
 *   - Register dump (all V regs, PC, SP, I, timers)
 *   - Opcode disassembly (printed before execution)
 *   - Breakpoints (up to 16, set/list/delete by address)
 *   - Memory inspector (hex+ASCII grid)
 *   - Watch registers (notify on value change during execution)
 */

#ifndef DEBUGGER_H
#define DEBUGGER_H

#include "chip8.h"
#include <stdbool.h>
#include <stdint.h>

/* Maximum simultaneous breakpoints */
#define DBG_MAX_BREAKPOINTS 16

/* Maximum watched registers */
#define DBG_MAX_WATCHES 16

/* -------------------------------------------------------------------------
 * Debugger state
 * ---------------------------------------------------------------------- */
typedef struct {
    bool    enabled;          /* True when --debug was passed              */
    bool    stepping;         /* True = pause after each opcode            */

    /* Breakpoints */
    uint16_t breakpoints[DBG_MAX_BREAKPOINTS];
    bool     bp_active[DBG_MAX_BREAKPOINTS];
    int      bp_count;

    /* Watched registers: indices 0–15 correspond to V0–VF */
    bool     watched[CHIP8_NUM_REGS];
    uint8_t  watch_prev[CHIP8_NUM_REGS]; /* previous values for change det. */
} Debugger;

/* -------------------------------------------------------------------------
 * Public API
 * ---------------------------------------------------------------------- */

/* Initialise the debugger (call after parsing --debug flag). */
void dbg_init(Debugger *dbg, bool enabled);

/* Called before chip8_step():
 *   - prints disassembly for the opcode at chip->PC
 *   - checks for breakpoints → forces step mode if hit
 *   - in step mode: blocks on stdin until Enter (step) or 'c' (continue)
 *     also handles 'b', 'bd', 'bl', 'm', 'w' commands
 */
void dbg_pre_step(Debugger *dbg, Chip8 *chip);

/* Called after chip8_step() with the opcode that was just executed:
 *   - prints register dump in step mode
 *   - checks watched registers for changes and prints notifications
 */
void dbg_post_step(Debugger *dbg, Chip8 *chip, uint16_t opcode);

/* Print formatted register dump to stdout. */
void dbg_print_registers(const Chip8 *chip);

/* Print hex+ASCII memory dump: 'len' bytes starting at 'addr'. */
void dbg_dump_memory(const Chip8 *chip, uint16_t addr, int len);

/* Set a breakpoint. Returns false if table is full or already set. */
bool dbg_set_breakpoint(Debugger *dbg, uint16_t addr);

/* Delete a breakpoint by address. Returns false if not found. */
bool dbg_delete_breakpoint(Debugger *dbg, uint16_t addr);

/* List all active breakpoints. */
void dbg_list_breakpoints(const Debugger *dbg);

/* Mark a register (0–15) as watched. */
void dbg_watch_register(Debugger *dbg, int reg_idx);

/* Parse and dispatch one debugger command line. */
void dbg_handle_command(Debugger *dbg, Chip8 *chip, const char *line);

#endif /* DEBUGGER_H */
