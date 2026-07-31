/*
 * chip8.c — CHIP-8 CPU, memory, opcode execution, and timers
 *
 * All 35 standard CHIP-8 opcodes are implemented here.
 * The disassembler covers every opcode with a named human-readable string.
 */

#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* -------------------------------------------------------------------------
 * Fontset — hex sprites for digits 0–F, each 5 bytes tall × 8 bits wide.
 * Stored starting at 0x050.
 * ---------------------------------------------------------------------- */
const uint8_t chip8_fontset[CHIP8_FONT_SIZE] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, /* 0 */
    0x20, 0x60, 0x20, 0x20, 0x70, /* 1 */
    0xF0, 0x10, 0xF0, 0x80, 0xF0, /* 2 */
    0xF0, 0x10, 0xF0, 0x10, 0xF0, /* 3 */
    0x90, 0x90, 0xF0, 0x10, 0x10, /* 4 */
    0xF0, 0x80, 0xF0, 0x10, 0xF0, /* 5 */
    0xF0, 0x80, 0xF0, 0x90, 0xF0, /* 6 */
    0xF0, 0x10, 0x20, 0x40, 0x40, /* 7 */
    0xF0, 0x90, 0xF0, 0x90, 0xF0, /* 8 */
    0xF0, 0x90, 0xF0, 0x10, 0xF0, /* 9 */
    0xF0, 0x90, 0xF0, 0x90, 0x90, /* A */
    0xE0, 0x90, 0xE0, 0x90, 0xE0, /* B */
    0xF0, 0x80, 0x80, 0x80, 0xF0, /* C */
    0xE0, 0x90, 0x90, 0x90, 0xE0, /* D */
    0xF0, 0x80, 0xF0, 0x80, 0xF0, /* E */
    0xF0, 0x80, 0xF0, 0x80, 0x80  /* F */
};

/* -------------------------------------------------------------------------
 * chip8_init — zero state, load fontset, seed RNG, set PC.
 * ---------------------------------------------------------------------- */
void chip8_init(Chip8 *c)
{
    memset(c, 0, sizeof(Chip8));
    c->PC      = CHIP8_ROM_START;
    c->running = true;
    c->halted  = false;

    /* Load fontset into memory at 0x050 */
    memcpy(&c->mem[CHIP8_FONT_START], chip8_fontset, CHIP8_FONT_SIZE);

    srand((unsigned)time(NULL));
}

/* -------------------------------------------------------------------------
 * chip8_load_rom — open binary ROM, validate size, copy to 0x200.
 * ---------------------------------------------------------------------- */
bool chip8_load_rom(Chip8 *c, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "[ERROR] Cannot open ROM: %s\n", path);
        return false;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    if (size > CHIP8_MAX_ROM_SIZE) {
        fprintf(stderr,
                "[ERROR] ROM too large: %ld bytes (max %d)\n",
                size, CHIP8_MAX_ROM_SIZE);
        fclose(f);
        return false;
    }

    size_t read = fread(&c->mem[CHIP8_ROM_START], 1, (size_t)size, f);
    fclose(f);

    if ((long)read != size) {
        fprintf(stderr, "[ERROR] Short read on ROM: got %zu of %ld bytes\n",
                read, size);
        return false;
    }

    return true;
}

/* -------------------------------------------------------------------------
 * chip8_tick_timers — decrement both timers at 60 Hz.
 * ---------------------------------------------------------------------- */
void chip8_tick_timers(Chip8 *c)
{
    if (c->delay_timer > 0) c->delay_timer--;
    if (c->sound_timer > 0) c->sound_timer--;
}

/* -------------------------------------------------------------------------
 * chip8_disassemble — human-readable disassembly of one opcode.
 * ---------------------------------------------------------------------- */
void chip8_disassemble(uint16_t opcode, uint16_t pc, char *buf, int bufsz)
{
    uint8_t  hi  = (opcode >> 8) & 0xFF;
    uint8_t  lo  = opcode & 0xFF;
    uint8_t  x   = (opcode >> 8) & 0x0F;
    uint8_t  y   = (opcode >> 4) & 0x0F;
    uint8_t  n   = opcode & 0x000F;
    uint8_t  kk  = opcode & 0x00FF;
    uint16_t nnn = opcode & 0x0FFF;

    (void)hi; (void)lo;

    switch (opcode & 0xF000) {

    case 0x0000:
        if      (opcode == 0x00E0)
            snprintf(buf, bufsz, "[0x%04X] %04X — CLS (clear display)", pc, opcode);
        else if (opcode == 0x00EE)
            snprintf(buf, bufsz, "[0x%04X] %04X — RET (return from subroutine)", pc, opcode);
        else
            snprintf(buf, bufsz, "[0x%04X] %04X — SYS 0x%03X (ignored)", pc, opcode, nnn);
        break;

    case 0x1000:
        snprintf(buf, bufsz, "[0x%04X] %04X — JP 0x%03X", pc, opcode, nnn);
        break;

    case 0x2000:
        snprintf(buf, bufsz, "[0x%04X] %04X — CALL 0x%03X", pc, opcode, nnn);
        break;

    case 0x3000:
        snprintf(buf, bufsz, "[0x%04X] %04X — SE V%X, 0x%02X  (skip if V%X == 0x%02X)",
                 pc, opcode, x, kk, x, kk);
        break;

    case 0x4000:
        snprintf(buf, bufsz, "[0x%04X] %04X — SNE V%X, 0x%02X  (skip if V%X != 0x%02X)",
                 pc, opcode, x, kk, x, kk);
        break;

    case 0x5000:
        snprintf(buf, bufsz, "[0x%04X] %04X — SE V%X, V%X  (skip if V%X == V%X)",
                 pc, opcode, x, y, x, y);
        break;

    case 0x6000:
        snprintf(buf, bufsz, "[0x%04X] %04X — LD V%X, 0x%02X  (V%X = 0x%02X)",
                 pc, opcode, x, kk, x, kk);
        break;

    case 0x7000:
        snprintf(buf, bufsz, "[0x%04X] %04X — ADD V%X, 0x%02X  (V%X += 0x%02X, no carry)",
                 pc, opcode, x, kk, x, kk);
        break;

    case 0x8000:
        switch (n) {
        case 0x0:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD V%X, V%X  (V%X = V%X)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x1:
            snprintf(buf, bufsz, "[0x%04X] %04X — OR V%X, V%X  (V%X |= V%X)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x2:
            snprintf(buf, bufsz, "[0x%04X] %04X — AND V%X, V%X  (V%X &= V%X)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x3:
            snprintf(buf, bufsz, "[0x%04X] %04X — XOR V%X, V%X  (V%X ^= V%X)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x4:
            snprintf(buf, bufsz, "[0x%04X] %04X — ADD V%X, V%X  (V%X += V%X, carry → VF)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x5:
            snprintf(buf, bufsz, "[0x%04X] %04X — SUB V%X, V%X  (V%X -= V%X, NOT borrow → VF)",
                     pc, opcode, x, y, x, y);
            break;
        case 0x6:
            snprintf(buf, bufsz, "[0x%04X] %04X — SHR V%X  (V%X >>= 1, lsb → VF)",
                     pc, opcode, x, x);
            break;
        case 0x7:
            snprintf(buf, bufsz, "[0x%04X] %04X — SUBN V%X, V%X  (V%X = V%X - V%X, NOT borrow → VF)",
                     pc, opcode, x, y, x, y, x);
            break;
        case 0xE:
            snprintf(buf, bufsz, "[0x%04X] %04X — SHL V%X  (V%X <<= 1, msb → VF)",
                     pc, opcode, x, x);
            break;
        default:
            snprintf(buf, bufsz, "[0x%04X] %04X — UNKNOWN 8xy%X", pc, opcode, n);
            break;
        }
        break;

    case 0x9000:
        snprintf(buf, bufsz, "[0x%04X] %04X — SNE V%X, V%X  (skip if V%X != V%X)",
                 pc, opcode, x, y, x, y);
        break;

    case 0xA000:
        snprintf(buf, bufsz, "[0x%04X] %04X — LD I, 0x%03X  (I = 0x%03X)",
                 pc, opcode, nnn, nnn);
        break;

    case 0xB000:
        snprintf(buf, bufsz, "[0x%04X] %04X — JP V0, 0x%03X  (PC = V0 + 0x%03X)",
                 pc, opcode, nnn, nnn);
        break;

    case 0xC000:
        snprintf(buf, bufsz, "[0x%04X] %04X — RND V%X, 0x%02X  (V%X = rand() & 0x%02X)",
                 pc, opcode, x, kk, x, kk);
        break;

    case 0xD000:
        snprintf(buf, bufsz, "[0x%04X] %04X — DRW V%X, V%X, %u  (draw %u-byte sprite at (V%X,V%X))",
                 pc, opcode, x, y, n, n, x, y);
        break;

    case 0xE000:
        if      (kk == 0x9E)
            snprintf(buf, bufsz, "[0x%04X] %04X — SKP V%X  (skip if key V%X pressed)",
                     pc, opcode, x, x);
        else if (kk == 0xA1)
            snprintf(buf, bufsz, "[0x%04X] %04X — SKNP V%X  (skip if key V%X NOT pressed)",
                     pc, opcode, x, x);
        else
            snprintf(buf, bufsz, "[0x%04X] %04X — UNKNOWN Ex%02X", pc, opcode, kk);
        break;

    case 0xF000:
        switch (kk) {
        case 0x07:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD V%X, DT  (V%X = delay timer)",
                     pc, opcode, x, x);
            break;
        case 0x0A:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD V%X, K  (wait for key, store in V%X)",
                     pc, opcode, x, x);
            break;
        case 0x15:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD DT, V%X  (delay timer = V%X)",
                     pc, opcode, x, x);
            break;
        case 0x18:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD ST, V%X  (sound timer = V%X)",
                     pc, opcode, x, x);
            break;
        case 0x1E:
            snprintf(buf, bufsz, "[0x%04X] %04X — ADD I, V%X  (I += V%X)",
                     pc, opcode, x, x);
            break;
        case 0x29:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD F, V%X  (I = sprite addr for digit V%X)",
                     pc, opcode, x, x);
            break;
        case 0x33:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD B, V%X  (BCD of V%X → mem[I..I+2])",
                     pc, opcode, x, x);
            break;
        case 0x55:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD [I], V0..V%X  (store V0–V%X at mem[I..])",
                     pc, opcode, x, x);
            break;
        case 0x65:
            snprintf(buf, bufsz, "[0x%04X] %04X — LD V0..V%X, [I]  (load V0–V%X from mem[I..])",
                     pc, opcode, x, x);
            break;
        default:
            snprintf(buf, bufsz, "[0x%04X] %04X — UNKNOWN Fx%02X", pc, opcode, kk);
            break;
        }
        break;

    default:
        snprintf(buf, bufsz, "[0x%04X] %04X — UNKNOWN", pc, opcode);
        break;
    }
}

/* -------------------------------------------------------------------------
 * chip8_step — fetch, decode, execute one opcode. Returns raw opcode.
 * ---------------------------------------------------------------------- */
uint16_t chip8_step(Chip8 *c)
{
    if (!c->running || c->halted)
        return 0;

    /* Fx0A: if we are blocked waiting for a key, do not advance */
    if (c->waiting_for_key) {
        for (int k = 0; k < CHIP8_NUM_KEYS; k++) {
            if (c->keys[k]) {
                c->V[c->key_dest_reg] = (uint8_t)k;
                c->waiting_for_key    = false;
                break;
            }
        }
        /* If still waiting, return without advancing PC */
        if (c->waiting_for_key)
            return 0;
    }

    /* --- Fetch ---------------------------------------------------------- */
    if (c->PC + 1 >= CHIP8_MEM_SIZE) {
        fprintf(stderr, "[ERROR] PC out of bounds: 0x%04X\n", c->PC);
        c->halted = false;
        c->running = false;
        return 0;
    }

    uint16_t opcode = ((uint16_t)c->mem[c->PC] << 8) | c->mem[c->PC + 1];
    c->PC += 2;

    /* --- Decode & Execute ---------------------------------------------- */
    uint8_t  x   = (opcode >> 8) & 0x0F;
    uint8_t  y   = (opcode >> 4) & 0x0F;
    uint8_t  n   = opcode & 0x000F;
    uint8_t  kk  = opcode & 0x00FF;
    uint16_t nnn = opcode & 0x0FFF;

    switch (opcode & 0xF000) {

    /* ----- 0x0000 ------------------------------------------------------- */
    case 0x0000:
        if (opcode == 0x00E0) {
            /* CLS — clear display */
            memset(c->display, 0, sizeof(c->display));
            c->draw_flag = true;
        } else if (opcode == 0x00EE) {
            /* RET — return from subroutine */
            if (c->SP == 0) {
                fprintf(stderr, "[ERROR] Stack underflow at PC=0x%04X\n", c->PC - 2);
                c->halted  = true;
                c->running = false;
            } else {
                c->SP--;
                c->PC = c->stack[c->SP];
            }
        }
        /* 0NNN (SYS) — ignored on modern interpreters */
        break;

    /* ----- 0x1000 — JP nnn ---------------------------------------------- */
    case 0x1000:
        c->PC = nnn;
        break;

    /* ----- 0x2000 — CALL nnn -------------------------------------------- */
    case 0x2000:
        if (c->SP >= CHIP8_STACK_DEPTH) {
            fprintf(stderr, "[ERROR] Stack overflow at PC=0x%04X\n", c->PC - 2);
            c->halted  = true;
            c->running = false;
        } else {
            c->stack[c->SP] = c->PC;
            c->SP++;
            c->PC = nnn;
        }
        break;

    /* ----- 0x3000 — SE Vx, kk ------------------------------------------ */
    case 0x3000:
        if (c->V[x] == kk) c->PC += 2;
        break;

    /* ----- 0x4000 — SNE Vx, kk ----------------------------------------- */
    case 0x4000:
        if (c->V[x] != kk) c->PC += 2;
        break;

    /* ----- 0x5000 — SE Vx, Vy ------------------------------------------ */
    case 0x5000:
        if (c->V[x] == c->V[y]) c->PC += 2;
        break;

    /* ----- 0x6000 — LD Vx, kk ------------------------------------------ */
    case 0x6000:
        c->V[x] = kk;
        break;

    /* ----- 0x7000 — ADD Vx, kk (no carry) ------------------------------ */
    case 0x7000:
        c->V[x] = (uint8_t)(c->V[x] + kk);
        break;

    /* ----- 0x8000 — Arithmetic / logical ------------------------------- */
    case 0x8000:
        switch (n) {
        case 0x0: /* LD Vx, Vy */
            c->V[x] = c->V[y];
            break;
        case 0x1: /* OR Vx, Vy */
            c->V[x] |= c->V[y];
            break;
        case 0x2: /* AND Vx, Vy */
            c->V[x] &= c->V[y];
            break;
        case 0x3: /* XOR Vx, Vy */
            c->V[x] ^= c->V[y];
            break;
        case 0x4: { /* ADD Vx, Vy — carry → VF */
            uint16_t result = (uint16_t)c->V[x] + c->V[y];
            c->V[0xF] = (result > 0xFF) ? 1 : 0;
            c->V[x]   = (uint8_t)(result & 0xFF);
            break;
        }
        case 0x5: { /* SUB Vx, Vy — NOT borrow → VF */
            uint8_t not_borrow = (c->V[x] >= c->V[y]) ? 1 : 0;
            c->V[x]   = (uint8_t)(c->V[x] - c->V[y]);
            c->V[0xF] = not_borrow;
            break;
        }
        case 0x6: { /* SHR Vx — lsb → VF */
            uint8_t lsb = c->V[x] & 0x01;
            c->V[x] >>= 1;
            c->V[0xF] = lsb;
            break;
        }
        case 0x7: { /* SUBN Vx, Vy — NOT borrow → VF */
            uint8_t not_borrow = (c->V[y] >= c->V[x]) ? 1 : 0;
            c->V[x]   = (uint8_t)(c->V[y] - c->V[x]);
            c->V[0xF] = not_borrow;
            break;
        }
        case 0xE: { /* SHL Vx — msb → VF */
            uint8_t msb = (c->V[x] >> 7) & 0x01;
            c->V[x] <<= 1;
            c->V[0xF] = msb;
            break;
        }
        default:
            fprintf(stderr, "[WARN] Unknown opcode: 0x%04X at PC=0x%04X\n",
                    opcode, c->PC - 2);
            break;
        }
        break;

    /* ----- 0x9000 — SNE Vx, Vy ----------------------------------------- */
    case 0x9000:
        if (c->V[x] != c->V[y]) c->PC += 2;
        break;

    /* ----- 0xA000 — LD I, nnn ------------------------------------------ */
    case 0xA000:
        c->I = nnn;
        break;

    /* ----- 0xB000 — JP V0, nnn ----------------------------------------- */
    case 0xB000:
        c->PC = nnn + c->V[0];
        break;

    /* ----- 0xC000 — RND Vx, kk ----------------------------------------- */
    case 0xC000:
        c->V[x] = (uint8_t)(rand() & 0xFF) & kk;
        break;

    /* ----- 0xD000 — DRW Vx, Vy, n -------------------------------------- */
    case 0xD000: {
        uint8_t xpos = c->V[x] % CHIP8_DISPLAY_W;
        uint8_t ypos = c->V[y] % CHIP8_DISPLAY_H;
        c->V[0xF] = 0;

        for (int row = 0; row < n; row++) {
            uint8_t sprite_byte = c->mem[c->I + row];
            int     py          = (ypos + row) % CHIP8_DISPLAY_H;

            for (int col = 0; col < 8; col++) {
                if (sprite_byte & (0x80 >> col)) {
                    int px  = (xpos + col) % CHIP8_DISPLAY_W;
                    int idx = py * CHIP8_DISPLAY_W + px;
                    if (c->display[idx]) c->V[0xF] = 1; /* collision */
                    c->display[idx] ^= 1;
                }
            }
        }
        c->draw_flag = true;
        break;
    }

    /* ----- 0xE000 — Key skip ------------------------------------------- */
    case 0xE000:
        if (kk == 0x9E) {
            /* SKP Vx — skip if key Vx pressed */
            if (c->V[x] < CHIP8_NUM_KEYS && c->keys[c->V[x]])
                c->PC += 2;
        } else if (kk == 0xA1) {
            /* SKNP Vx — skip if key Vx NOT pressed */
            if (c->V[x] >= CHIP8_NUM_KEYS || !c->keys[c->V[x]])
                c->PC += 2;
        } else {
            fprintf(stderr, "[WARN] Unknown opcode: 0x%04X at PC=0x%04X\n",
                    opcode, c->PC - 2);
        }
        break;

    /* ----- 0xF000 — Misc ----------------------------------------------- */
    case 0xF000:
        switch (kk) {
        case 0x07: /* LD Vx, DT */
            c->V[x] = c->delay_timer;
            break;
        case 0x0A: /* LD Vx, K — block until key pressed */
            c->waiting_for_key = true;
            c->key_dest_reg    = x;
            break;
        case 0x15: /* LD DT, Vx */
            c->delay_timer = c->V[x];
            break;
        case 0x18: /* LD ST, Vx */
            c->sound_timer = c->V[x];
            break;
        case 0x1E: /* ADD I, Vx */
            c->I = (uint16_t)(c->I + c->V[x]);
            break;
        case 0x29: /* LD F, Vx — set I to font sprite address */
            c->I = (uint16_t)(CHIP8_FONT_START + (c->V[x] & 0x0F) * 5);
            break;
        case 0x33: /* LD B, Vx — BCD */
            c->mem[c->I]     = c->V[x] / 100;
            c->mem[c->I + 1] = (c->V[x] / 10) % 10;
            c->mem[c->I + 2] = c->V[x] % 10;
            break;
        case 0x55: /* LD [I], V0..Vx — store registers */
            for (int i = 0; i <= x; i++)
                c->mem[c->I + i] = c->V[i];
            break;
        case 0x65: /* LD V0..Vx, [I] — load registers */
            for (int i = 0; i <= x; i++)
                c->V[i] = c->mem[c->I + i];
            break;
        default:
            fprintf(stderr, "[WARN] Unknown opcode: 0x%04X at PC=0x%04X\n",
                    opcode, c->PC - 2);
            break;
        }
        break;

    /* ----- Unknown ------------------------------------------------------- */
    default:
        fprintf(stderr, "[WARN] Unknown opcode: 0x%04X at PC=0x%04X\n",
                opcode, c->PC - 2);
        break;
    }

    return opcode;
}
