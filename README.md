# CHIP-8 Emulator

A fully functional emulator for a fantasy computer from 1977 that nobody asked you to revive.
And yet here we are.

---

## What is CHIP-8

CHIP-8 is an interpreted programming language designed in 1977 so that hobbyists could write
games for microcomputers. It has 35 opcodes. Thirty-five. Your calculator watch has more
computational ambition. The display is 64 by 32 pixels, which is smaller than the loading
spinner on most websites today.

Despite this, people spent years writing Pong, Tetris, and Space Invaders for it.
We respect the hustle.

---

## Requirements

- GCC
- SDL2
- A Linux machine, or WSL, or the emotional fortitude to figure out your own setup
- A ROM file, because this thing does not come with games

Install SDL2 like a person who reads documentation:

```bash
# Ubuntu / Debian
sudo apt install gcc libsdl2-dev make

# Fedora
sudo dnf install gcc SDL2-devel

# Arch (you already know, you use Arch)
sudo pacman -S gcc sdl2
```

---

## Building

```bash
make
```

That is it. One command. If it fails, the error message will tell you exactly what is wrong
and you will ignore it and come back twenty minutes later to find it was a missing semicolon.

---

## Running

```bash
./chip8 roms/pong.ch8
```

The window is 640 by 320 pixels. Yes, it is small. No, you cannot make it bigger without
editing the source. You are running software from 1977 on hardware that can simulate
entire galaxies. Perspective is a gift.

---

## Controls

The CHIP-8 keypad was a 16-key hex grid. Your keyboard is not that. So we did the only
reasonable thing and mapped it like this:

```
What CHIP-8 expects     What you actually press
       1 2 3 C                 1 2 3 4
       4 5 6 D                 Q W E R
       7 8 9 E                 A S D F
       A 0 B F                 Z X C V
```

For Pong specifically:

- `1` moves your paddle up
- `Q` moves your paddle down
- The right paddle is controlled by the computer, which will absolutely destroy you
  because it has no lag, no existential doubt, and nowhere to be

Press `Escape` to quit, or just close the window like a normal person.

---

## The Debugger

If you launched with `--debug`, congratulations, you are now a systems programmer.
The emulator will pause before every single opcode and wait for you to decide what to do.

```bash
./chip8 --debug roms/pong.ch8
```

### Commands

| Command | What it does |
|---|---|
| `[Enter]` | Execute one instruction. Feel powerful. |
| `c` | Stop babysitting and let the ROM run |
| `b 0x02A0` | Set a breakpoint. The emulator will pause when PC gets there |
| `bd 0x02A0` | Delete a breakpoint because you set it wrong |
| `bl` | List your breakpoints so you remember what past-you was thinking |
| `m 0x200 32` | Dump 32 bytes of memory as a hex grid. Very hacker. Very cool. |
| `w VF` | Watch a register. Get notified every time it changes. Obsess. |
| `r` | Print all registers right now immediately |
| `q` | Give up and quit |

### What the register dump looks like

```
+----- REGISTERS ----------------------------------------+
| PC: 0x0204  SP:  1  I: 0x0300  DT:  60  ST:   0       |
| V0:00 V1:FF V2:04 V3:00 V4:00 V5:00 V6:00 V7:00       |
| V8:00 V9:00 VA:02 VB:00 VC:00 VD:00 VE:00 VF:01       |
+--------------------------------------------------------+
```

VF is the flag register. It gets set to 1 when sprites collide and when math overflows.
Do not use VF to store your own data. The emulator will happily let you do it and your
program will behave in deeply personal ways that you will not enjoy debugging.

---

## The Flickering

You may have noticed sprites flicker. This is not a bug in our code.
This is a design choice made in 1977 by people who did not own oscilloscopes.

CHIP-8 draws sprites by XORing them onto the display. To move a sprite, games erase it
(XOR again, turning pixels off) and then redraw it one position over. Between those two
operations there is a single frame where the sprite simply does not exist.

We fixed this with display persistence. Pixels that get erased stay white for two more
frames before going black. The flicker is gone. The engineers of 1977 did not have this
option because they were busy inventing the future with 4 kilobytes of RAM.

---

## Architecture Overview

For the curious or the bored:

- **chip8.c** -- The brain. 35 opcodes. Stack. Timers. The whole miserable beautiful thing.
- **display.c** -- SDL2 rendering. Takes a 64x32 array of ones and zeros and turns it into
  a window your eyes can process.
- **input.c** -- Converts the keys you press into the keys a 1977 fantasy computer expects.
- **debugger.c** -- Lets you pause execution, inspect memory, and feel like you understand
  what is happening, even when you do not.
- **main.c** -- The loop. Fetch. Decode. Execute. Render. Sleep. Repeat until you press Escape.

---

## Where to Get ROMs

This emulator does not come with ROMs because of copyright reasons that are genuinely
hilarious given that the software is nearly fifty years old.

- https://github.com/kripod/chip8-roms -- Has most of the classics
- https://github.com/dmatlack/chip8/tree/master/roms -- More options
- `BC_test.ch8` -- A ROM that tests every opcode and tells you what passes. Run this first.
  If something fails, you will know immediately and specifically, which is more than most
  software gives you.

---

## Known Limitations

- Sound is a 440 Hz square wave beep. It sounds like a smoke detector with opinions.
  This is accurate to the original hardware.
- The window cannot be resized at runtime. Edit `DISPLAY_SCALE` in display.c and recompile
  like it is 1987.
- Some ROMs behave differently depending on whether `Fx55`/`Fx65` advance the I register.
  Ours does not. If a ROM misbehaves, this is probably why.

---

## Final Thoughts

You just compiled and ran a complete virtual machine for a computer that never physically
existed, written in C, displaying graphics through a library named after a direct media
layer, on hardware a billion times more powerful than anything the original designers
ever imagined.

Go play Pong. You earned it.
