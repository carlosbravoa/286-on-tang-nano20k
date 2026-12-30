# The SVGA mode, for whoever writes a display driver

What the video hardware of this machine offers in 640x480 with 256 colours, and what it leaves to the driver. It
describes versions 1.0 and 1.1 (BIOS v1.0, v1.1). It says nothing about any operating system. Numbers ending in h are hexadecimal.

Sources, if something here is not clear: `rtl/pc286_core.sv` (ports, memory map), `rtl/video.sv` (picture, palette),
`bios/video.asm` (from the line "VESA" on). A working example: `tests/svgacard.asm`.

## In short

| | |
|---|---|
| CPU | 80286 at 25.3 MHz, 16-bit; no FPU, no 386 instructions (they give INT 6, a few undefined opcodes stop the CPU: `docs/open-problems.md`) |
| Mode | one: 640x480, 256 colours, 60 Hz (VESA mode 101h) |
| Pixel format | packed, one byte a pixel, a palette index; left to right, top to bottom |
| Line length | 640 bytes, fixed |
| Frame buffer | physical 7B0000h, 307,200 bytes (to 7FAFFFh), then 20,480 bytes off screen |
| Ways to reach it | linear, above 1 MB (protected mode); or 64 KB at a time at A0000h |
| Palette | 256 entries of 6+6+6 bits, ports 3C7h-3C9h |
| Helped by hardware | nothing: no blitter, fill, line drawing, clipping, colour expansion or hardware cursor |
| Interrupt at the retrace | none: poll port 3DAh |

## Memory

| Physical address | What |
|---|---|
| 0A0000h-0AFFFFh | window on the frame buffer while the mode is on |
| 780000h-7AFFFFh | ordinary extended memory: **not video**, belongs to other programs |
| 7B0000h-7FAFFFh | the picture: pixel (x, y) is at 7B0000h + 640*y + x |
| 7FB000h-7FFFFFh | 20,480 bytes (32 lines) off screen, free for the driver |

- The BIOS reports 6848 KB of extended memory (up to 7AFFFFh), so XMS drivers do not hand out the frame buffer.
- **The 16-colour modes and mode X keep their planes in 7C0000h-7FFFFFh.** Whoever sets one of those modes destroys most
  of the picture and the off-screen part. Text modes and mode 13h do not touch them. A driver that comes back
  from another mode must draw everything again, and load again what it kept off screen.
- Reads and writes, bytes and words, at even or odd addresses, all work. Reading gives what was written.
- The CPU's cache needs no care: writes go through to the memory the picture is read from.

### Linear access (protected mode)

The frame buffer is always there at 7B0000h, whatever the mode and the bank. **A20 must be on.** A 286 segment is 64 KB
at most, so the picture needs five descriptors (writable data, limit FFFFh):

| Base | Holds bytes | |
|---|---|---|
| 7B0000h | 00000h-0FFFFh | |
| 7C0000h | 10000h-1FFFFh | |
| 7D0000h | 20000h-2FFFFh | |
| 7E0000h | 30000h-3FFFFh | |
| 7F0000h | 40000h-4FFFFh | the picture ends at offset AFFFh; off-screen memory B000h-FFFFh |

No port has to be written to go from one to the next. This is the way to prefer: no bank to save and restore, and source
and destination may be in different 64 KB. Bases need not be multiples of 64 KB: one at the start of a line
(limit FFFFh) covers 102 whole lines.

Checked in the simulator with the whole system (`tests/svgalinear.asm`): written through the five segments, read back through
the window, and the other way round. On the board only the window has been used so far.

### The window (real mode, or protected mode)

A0000h-AFFFFh shows one bank of 64 KB, for reading and writing. There is one window: a copy between two banks goes
through a buffer, or uses the linear addresses.

**Port EFh**, read and write, bits 2-0: the bank shown, counted from 780000h.

| Value | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|
| VESA bank | 0 | 1 | 2 | 3 | 4 |

- **Never write 0, 1 or 2**: the window then shows extended memory of other programs.
- The change holds from the next instruction on. No wait is needed.
- The port can be read, so an interrupt routine that draws can save the bank and put it back.
- The window works only while bit 5 of port EAh is set. In other modes A0000h is that mode's memory.

### Lines that cross a bank

64 KB is not a multiple of 640. These four lines lie in two banks (and in two of the descriptors above):

| Line | First x in the next bank |
|---|---|
| 102 | 256 |
| 204 | 512 |
| 307 | 128 |
| 409 | 384 |

## Setting the mode

Through the BIOS, in real mode: `AX=4F02h, BX=0101h, INT 10h`; AX=004Fh if it worked. It:
- sets the registers and the palette as for mode 13h, clears the picture **always** (bit 15 of BX is ignored) and the
  off-screen memory, and leaves bank 0 in the window;
- writes 5Fh to 0040:0049, the BIOS's mode byte.

Without the BIOS, or to come back without clearing the picture: `AX=0013h, INT 10h` (it clears the 64 KB at A0000h, which
is other memory than the frame buffer), then

    mov al, 20h
    out 0EAh, al            ; 640x480 in 256 colours
    mov al, 3
    out 0EFh, al            ; bank 0
    mov byte [0040:0049], 5Fh

The palette is then mode 13h's, so load your own. Do write the mode byte: INT 10h and the tool that takes pictures of the screen look at it.

**Leaving:** any `AH=0, INT 10h` (for example AX=0003h). It writes EAh itself.

**Port EAh**, read and write: bit 5 = this mode; the other bits belong to the other modes and must be 0 with it. Reading it tells
whether the mode is on.

A reset of the CPU alone (how a 286 leaves protected mode) changes neither the mode, the bank, the palette nor the picture.

## BIOS functions

All in real mode. There is no protected-mode interface: from protected mode use the ports.

| INT 10h, AX | |
|---|---|
| 4F00h | information, 256 bytes at ES:DI; version 1.2; maker's text "286 on Tang Nano 20K" |
| 4F01h | mode information for CX=101h: window A only, granularity 64 KB, no linear address given (VBE 1.2 has no field for it) |
| 4F02h, 4F03h | set and get the mode |
| 4F05h | bank DX = 0-4 (BH=0 set, BH=1 get); the far routine from 4F01h does the same |
| 4F06h | line length: only 640 is accepted |
| 4F07h | start of the picture: CX=0, DX = 0-32 lines |
| 4F08h | palette width: always 6 bits |

4F04h (save the state) is not there. The BIOS writes no text and no pixels in this mode: AH=06h-0Ah and 0Ch-0Eh do nothing.
The palette calls (AH=10h) work.

**To recognise the machine:** 4F00h, and compare the maker's text. Do not probe ports EAh and EFh on an unknown PC.

## Palette

As a VGA's:
- Write: index to 3C8h, then red, green, blue (0-63) to 3C9h. The index goes up by one after each three.
- Read: index to 3C7h, then three reads of 3C9h.
- An entry changes when its blue is written. There is no need to wait for the retrace: no snow, but a change in the middle of a
  frame can be seen for that frame.
- The mask, 3C6h, does nothing: writes are ignored and it reads FFh.
- The attribute registers (3C0h) do not count in this mode. No colours are reserved and there is no border.
- Write and read index are separate, but a sequence of three must not be broken by another one: keep interrupts off, or
  keep palette work out of interrupt routines.

## Retrace

Port 3DAh, read: bit 3 = vertical sync (two lines, about 64 us, of each 16.7 ms), bit 0 = outside the picture (at the sides and
above and below). Vertical sync starts 10 lines after the last line of the picture, and the vertical blank lasts 45 lines (1.4 ms).
There is no interrupt; a poll that comes less often than each 64 us can miss bit 3.

There is no room for a second page, so drawing goes to the visible picture. What takes longer than the blank can be
seen while it is drawn.

## Moving the picture

- Start: CRTC (3D4h/3D5h) registers 0Ch (high) and 0Dh (low), in units of **16 bytes**; 40 = one line. Keep it at 0 to 1280
  (32 lines); beyond that the picture runs past the end of the memory.
- Line compare works too (registers 18h, 07h bit 4, 09h bit 6): below that line the picture starts again from 7B0000h. The mode set
  leaves it at 3FFh, off.
- The line length (13h) is ignored. The sequencer's and graphics controller's registers (3C4h, 3CEh) have no effect on this memory:
  no planes, masks, latches or logical operations.
- Port 3D8h bit 3 = 0 makes the screen black without losing anything; the mode set leaves 0Ah there.

## What the driver has to do itself

1. **All drawing**, with the CPU: fills, copies with all raster operations, patterns, lines, text, clipping.
2. **Text**: turning one-bit glyphs into bytes. It is worth making fast: for example a table that turns 4 bits into 4 pixels.
3. **The mouse pointer**: save what is below it, draw it, put it back; and hide it, or leave it out, when something is drawn
   there. If an interrupt moves it, protect it against the drawing code, and the bank port if the window is used.
4. **The palette**: which colours are fixed, matching, loading.
5. **Splits at 64 KB**, in both directions for overlapping copies.
6. **Coming back** from other modes: set the mode, load the palette, draw all again.

The off-screen 20,480 bytes fit the pointer's saved background and shape, a pattern brush, or some glyphs; not a cache of windows.

## Speed

Clocks at 25.3 MHz, from the simulator with the board's memory timing (`docs/optimizations.md`). They were measured on ordinary memory and
mode 13h; the SVGA mode itself has not been measured. Its picture takes more memory time, so expect somewhat less.

| | Clocks per word | A whole screen (calculated) |
|---|---|---|
| Fill, `rep stosw` | 2.6 | 16 ms |
| Copy, `rep movsw` | 5.4 | 33 ms |

- Prefer `rep stosw` and `rep movsw` to loops: one instruction instead of several for each word.
- Align the destination to a word: a word at an odd address takes two accesses.
- Writes wait in a buffer of 8 bytes, and neighbours go out together: write in order of address, along lines.
- Reads come from a cache of 32 KB with lines of 16 bytes. Reading the screen is no slower than reading other memory, so
  read-modify-write operations need no copy of the screen in memory.
- Vertical lines are the slow case: each pixel is an SDRAM write of its own.

## Checking it

- **Test card:** `tests/svgacard.asm` (`nasm -DCOM -f bin tests/svgacard.asm -o SVGACARD.COM`) shows that the mode works before the driver is blamed.
- **Without a board:** `make build/simsys`; `--ppm FILE` writes the picture as the monitor gets it, with the real palette. It runs far slower than the board.
- **On the board:** `tools/pc286ctl.py shot FILE.png` takes the picture over the serial link, about half a minute. It uses mode
  13h's colours, not the ones the driver loaded, so look at shapes there and at colours on the monitor.
- Worth testing: the four lines that cross a bank; x = 0 and 639, y = 0 and 479; overlapping copies in all four
  directions across 64 KB; the pointer while something draws below it; leaving to text, 16-colour modes and mode 13h, and back.

## Limits of the build

- The mode needs the 525-line raster, which is what v1.0.0 has. A build with `LINES=449` cannot show it.
- 89 % of the FPGA's logic cells are used. Hardware help, a pointer for example, would have to be small; the driver should not count on it.
