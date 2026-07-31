/*
 * debugger.c — CHIP-8 integrated opcode-level debugger
 *
 * All debugger features are implemented here:
 *   - Step mode with blocking stdin input
 *   - Breakpoints (set/delete/list)
 *   - Register dump
 *   - Memory hex+ASCII inspector
 *   - Watched register change notifications
 *   - Disassembly via chip8_disassemble()
 *
 * Commands accepted at the debugger prompt:
 *   [Enter]          — single-step one opcode
 *   c                — continue free-running until next breakpoint
 *   b 0xADDR        — set breakpoint at address
 *   bd 0xADDR       — delete breakpoint
 *   bl               — list all breakpoints
 *   m 0xADDR N      — dump N bytes of memory starting at address
 *   w VN            — watch register VN (0–F)
 *   r                — print register dump
 *   q                — quit emulator
 */

#include "debugger.h"
#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ANSI colour helpers (gracefully degrade if terminal doesn't support) */
#define COL_RESET  "\033[0m"
#define COL_CYAN   "\033[36m"
#define COL_YELLOW "\033[33m"
#define COL_GREEN  "\033[32m"
#define COL_RED    "\033[31m"
#define COL_BOLD   "\033[1m"

/* -------------------------------------------------------------------------
 * dbg_init
 * ---------------------------------------------------------------------- */
void dbg_init(Debugger *dbg, bool enabled)
{
    memset(dbg, 0, sizeof(Debugger));
    dbg->enabled  = enabled;
    dbg->stepping = enabled; /* Start in step mode when debug is active */
}

/* -------------------------------------------------------------------------
 * dbg_print_registers — formatted register dump
 * ---------------------------------------------------------------------- */
void dbg_print_registers(const Chip8 *chip)
{
    printf(COL_BOLD COL_CYAN
           "┌─────────────────────── REGISTERS ───────────────────────┐\n"
           COL_RESET);

    printf(COL_CYAN "│ " COL_RESET
           "PC: " COL_YELLOW "0x%04X" COL_RESET
           "  SP: " COL_YELLOW "%2u" COL_RESET
           "  I: " COL_YELLOW "0x%04X" COL_RESET
           "  DT: " COL_YELLOW "%3u" COL_RESET
           "  ST: " COL_YELLOW "%3u" COL_RESET
           COL_CYAN "                     │\n" COL_RESET,
           chip->PC, chip->SP, chip->I,
           chip->delay_timer, chip->sound_timer);

    printf(COL_CYAN "│ " COL_RESET);
    for (int i = 0; i < 8; i++) {
        printf("V%X:" COL_YELLOW "%02X" COL_RESET " ", i, chip->V[i]);
    }
    printf(COL_CYAN "        │\n" COL_RESET);

    printf(COL_CYAN "│ " COL_RESET);
    for (int i = 8; i < 16; i++) {
        printf("V%X:" COL_YELLOW "%02X" COL_RESET " ", i, chip->V[i]);
    }
    printf(COL_CYAN "       │\n" COL_RESET);

    printf(COL_BOLD COL_CYAN
           "└──────────────────────────────────────────────────────────┘\n"
           COL_RESET);
}

/* -------------------------------------------------------------------------
 * dbg_dump_memory — hex+ASCII grid, 16 bytes per row
 * ---------------------------------------------------------------------- */
void dbg_dump_memory(const Chip8 *chip, uint16_t addr, int len)
{
    if (len <= 0) len = 16;
    if (addr + len > CHIP8_MEM_SIZE)
        len = CHIP8_MEM_SIZE - addr;

    printf(COL_BOLD "Memory dump: 0x%04X – 0x%04X\n" COL_RESET,
           addr, (uint16_t)(addr + len - 1));
    printf("         00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F  ASCII\n");
    printf("         -----------------------------------------------  ----------------\n");

    for (int base = 0; base < len; base += 16) {
        printf(COL_YELLOW "0x%04X:  " COL_RESET, addr + base);

        int row_len = (len - base < 16) ? (len - base) : 16;

        /* Hex bytes */
        for (int col = 0; col < 16; col++) {
            if (col < row_len) {
                uint8_t b = chip->mem[(addr + base + col) & 0xFFF];
                printf("%02X ", b);
            } else {
                printf("   ");
            }
        }

        /* ASCII column */
        printf(" ");
        for (int col = 0; col < row_len; col++) {
            uint8_t b = chip->mem[(addr + base + col) & 0xFFF];
            printf("%c", isprint(b) ? b : '.');
        }
        printf("\n");
    }
}

/* -------------------------------------------------------------------------
 * dbg_set_breakpoint
 * ---------------------------------------------------------------------- */
bool dbg_set_breakpoint(Debugger *dbg, uint16_t addr)
{
    /* Check if already set */
    for (int i = 0; i < DBG_MAX_BREAKPOINTS; i++) {
        if (dbg->bp_active[i] && dbg->breakpoints[i] == addr) {
            printf("[DBG] Breakpoint already set at 0x%04X\n", addr);
            return false;
        }
    }

    /* Find a free slot */
    for (int i = 0; i < DBG_MAX_BREAKPOINTS; i++) {
        if (!dbg->bp_active[i]) {
            dbg->breakpoints[i] = addr;
            dbg->bp_active[i]   = true;
            dbg->bp_count++;
            printf(COL_GREEN "[DBG] Breakpoint set at 0x%04X\n" COL_RESET, addr);
            return true;
        }
    }

    printf(COL_RED "[DBG] Breakpoint table full (%d max)\n" COL_RESET,
           DBG_MAX_BREAKPOINTS);
    return false;
}

/* -------------------------------------------------------------------------
 * dbg_delete_breakpoint
 * ---------------------------------------------------------------------- */
bool dbg_delete_breakpoint(Debugger *dbg, uint16_t addr)
{
    for (int i = 0; i < DBG_MAX_BREAKPOINTS; i++) {
        if (dbg->bp_active[i] && dbg->breakpoints[i] == addr) {
            dbg->bp_active[i] = false;
            dbg->bp_count--;
            printf(COL_GREEN "[DBG] Breakpoint deleted at 0x%04X\n" COL_RESET, addr);
            return true;
        }
    }
    printf(COL_RED "[DBG] No breakpoint at 0x%04X\n" COL_RESET, addr);
    return false;
}

/* -------------------------------------------------------------------------
 * dbg_list_breakpoints
 * ---------------------------------------------------------------------- */
void dbg_list_breakpoints(const Debugger *dbg)
{
    int found = 0;
    printf(COL_BOLD "[DBG] Active breakpoints:\n" COL_RESET);
    for (int i = 0; i < DBG_MAX_BREAKPOINTS; i++) {
        if (dbg->bp_active[i]) {
            printf("      [%2d] 0x%04X\n", i, dbg->breakpoints[i]);
            found++;
        }
    }
    if (!found)
        printf("      (none)\n");
}

/* -------------------------------------------------------------------------
 * dbg_watch_register
 * ---------------------------------------------------------------------- */
void dbg_watch_register(Debugger *dbg, int reg_idx)
{
    if (reg_idx < 0 || reg_idx >= CHIP8_NUM_REGS) {
        printf(COL_RED "[DBG] Invalid register index %d\n" COL_RESET, reg_idx);
        return;
    }
    dbg->watched[reg_idx] = true;
    printf(COL_GREEN "[DBG] Watching V%X\n" COL_RESET, reg_idx);
}

/* -------------------------------------------------------------------------
 * dbg_handle_command — parse one command string from the debugger prompt
 * ---------------------------------------------------------------------- */
void dbg_handle_command(Debugger *dbg, Chip8 *chip, const char *line)
{
    /* Strip trailing whitespace/newline */
    char cmd[256];
    strncpy(cmd, line, sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = '\0';
    int len = (int)strlen(cmd);
    while (len > 0 && (cmd[len-1] == '\n' || cmd[len-1] == '\r' ||
                       cmd[len-1] == ' '))
        cmd[--len] = '\0';

    if (cmd[0] == '\0') {
        /* Empty line = single step */
        return; /* handled by caller */
    }

    /* --- c — continue -------------------------------------------------- */
    if (strcmp(cmd, "c") == 0) {
        dbg->stepping = false;
        printf("[DBG] Continuing...\n");
        return;
    }

    /* --- r — register dump --------------------------------------------- */
    if (strcmp(cmd, "r") == 0) {
        dbg_print_registers(chip);
        return;
    }

    /* --- q — quit ------------------------------------------------------- */
    if (strcmp(cmd, "q") == 0) {
        chip->running = false;
        return;
    }

    /* --- bl — list breakpoints ----------------------------------------- */
    if (strcmp(cmd, "bl") == 0) {
        dbg_list_breakpoints(dbg);
        return;
    }

    /* --- b 0xADDR — set breakpoint ------------------------------------- */
    if (cmd[0] == 'b' && cmd[1] == ' ') {
        char *arg = cmd + 2;
        while (*arg == ' ') arg++;
        uint16_t addr = (uint16_t)strtol(arg, NULL, 0);
        dbg_set_breakpoint(dbg, addr);
        return;
    }

    /* --- bd 0xADDR — delete breakpoint --------------------------------- */
    if (cmd[0] == 'b' && cmd[1] == 'd' && cmd[2] == ' ') {
        char *arg = cmd + 3;
        while (*arg == ' ') arg++;
        uint16_t addr = (uint16_t)strtol(arg, NULL, 0);
        dbg_delete_breakpoint(dbg, addr);
        return;
    }

    /* --- m 0xADDR N — memory dump -------------------------------------- */
    if (cmd[0] == 'm' && cmd[1] == ' ') {
        char *rest = cmd + 2;
        while (*rest == ' ') rest++;
        char *end;
        uint16_t addr = (uint16_t)strtol(rest, &end, 0);
        int len = 16;
        while (*end == ' ') end++;
        if (*end != '\0')
            len = (int)strtol(end, NULL, 0);
        dbg_dump_memory(chip, addr, len);
        return;
    }

    /* --- w VN — watch register ----------------------------------------- */
    if (cmd[0] == 'w' && cmd[1] == ' ') {
        char *arg = cmd + 2;
        while (*arg == ' ') arg++;

        /* Accept "V0".."VF" or "v0".."vf" */
        if (tolower((unsigned char)arg[0]) == 'v') {
            arg++;
            int reg = (int)strtol(arg, NULL, 16);
            if (reg >= 0 && reg < CHIP8_NUM_REGS)
                dbg_watch_register(dbg, reg);
            else
                printf(COL_RED "[DBG] Invalid register: V%s\n" COL_RESET, arg);
        } else {
            printf(COL_RED "[DBG] Syntax: w VN  (e.g. w VF)\n" COL_RESET);
        }
        return;
    }

    printf(COL_RED "[DBG] Unknown command: '%s'\n" COL_RESET, cmd);
    printf("[DBG] Commands: [Enter]=step  c=continue  b 0xADDR=break  bd 0xADDR=del\n"
           "                bl=list-breaks  m 0xADDR N=memory  w VN=watch  r=regs  q=quit\n");
}

/* -------------------------------------------------------------------------
 * dbg_pre_step — check breakpoints, print disassembly, block in step mode
 * ---------------------------------------------------------------------- */
void dbg_pre_step(Debugger *dbg, Chip8 *chip)
{
    if (!dbg->enabled) return;

    /* Check breakpoints */
    for (int i = 0; i < DBG_MAX_BREAKPOINTS; i++) {
        if (dbg->bp_active[i] && dbg->breakpoints[i] == chip->PC) {
            printf(COL_RED COL_BOLD
                   "\n*** BREAKPOINT HIT at 0x%04X ***\n"
                   COL_RESET, chip->PC);
            dbg->stepping = true;
            break;
        }
    }

    /* Fetch opcode for display only (do NOT advance PC) */
    if (chip->PC + 1 < CHIP8_MEM_SIZE) {
        uint16_t opcode = ((uint16_t)chip->mem[chip->PC] << 8) |
                           chip->mem[chip->PC + 1];

        char disasm[128];
        chip8_disassemble(opcode, chip->PC, disasm, sizeof(disasm));
        printf(COL_CYAN "  %s\n" COL_RESET, disasm);
    }

    /* If not in step mode, just return */
    if (!dbg->stepping) return;

    /* --- Step mode: block on stdin ------------------------------------- */
    dbg_print_registers(chip);

    while (1) {
        printf(COL_BOLD "[dbg]> " COL_RESET);
        fflush(stdout);

        char line[256];
        if (!fgets(line, sizeof(line), stdin)) {
            /* EOF — continue */
            dbg->stepping = false;
            break;
        }

        /* Strip newline for comparison */
        char trimmed[256];
        strncpy(trimmed, line, sizeof(trimmed)-1);
        trimmed[sizeof(trimmed)-1] = '\0';
        int tlen = (int)strlen(trimmed);
        while (tlen > 0 && (trimmed[tlen-1] == '\n' || trimmed[tlen-1] == '\r'))
            trimmed[--tlen] = '\0';

        if (trimmed[0] == '\0') {
            /* Empty = single step → break out of input loop, execute 1 op */
            break;
        }

        if (strcmp(trimmed, "c") == 0) {
            dbg->stepping = false;
            printf("[DBG] Continuing free-run...\n");
            break;
        }

        /* Other commands (breakpoints, memory, etc.) */
        dbg_handle_command(dbg, chip, line);

        /* After non-step commands, re-print prompt */
        if (!chip->running) break;
    }
}

/* -------------------------------------------------------------------------
 * dbg_post_step — check watched registers and print change notifications
 * ---------------------------------------------------------------------- */
void dbg_post_step(Debugger *dbg, Chip8 *chip, uint16_t opcode)
{
    if (!dbg->enabled) return;

    char disasm[128];
    chip8_disassemble(opcode, chip->PC - 2, disasm, sizeof(disasm));

    for (int i = 0; i < CHIP8_NUM_REGS; i++) {
        if (dbg->watched[i] && chip->V[i] != dbg->watch_prev[i]) {
            printf(COL_YELLOW
                   "[WATCH] V%X changed: 0x%02X → 0x%02X  (opcode: %04X)\n"
                   COL_RESET,
                   i, dbg->watch_prev[i], chip->V[i], opcode);
            dbg->watch_prev[i] = chip->V[i];
        }
    }
}
