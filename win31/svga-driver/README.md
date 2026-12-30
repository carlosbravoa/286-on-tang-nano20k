# Windows 3.1 in 256 colours

A display driver for the machine's SVGA mode (VESA 101h, 640x480, 256 colours), for Windows 3.1 in
standard mode on the 286.

**State:** runs under Windows 3.1 on the board (first time 2026-12-30), and passes the tests below, which run it on
an emulated 286 with a small imitation of Windows. With a bitstream from before the
scan-out fix (e3fa1f2; v1.0.0 is one) the picture jumps by a line now and then, when Windows reads much memory: a fault of the
video, not of the driver (`tests/scanout_test.cpp`).

What to expect: Windows 3.1 draws plain colours by mixing its 20 fixed ones, also with 256 colours, and its icons and
the cards of Solitaire have 16. The other 236 are for programs that ask for them: open a picture of 256 colours in Paintbrush.

It is made from the 256-colour driver for Video 7 cards in the Windows 3.1 source. That source is
Microsoft's and **is not here**, nor is a driver built from it: this directory has only the new parts and a list
of changes (a few single instructions in it repeat the original's), and needs your own copy of the source. The result is for your own machine; do not publish it.

| File | |
|---|---|
| `src/board.asm` | recognises the machine (elsewhere the driver refuses to load), selectors for the picture, mode set |
| `src/fastblt.asm` | the common bit block transfers: fills, inversions, patterns, copies and scrolling, with string instructions |
| `src/btext.asm` | text, four points at a time |
| `src/bcursor.asm` | the mouse pointer, drawn by software |
| `edits.py` | the changes to the original, by line number |
| `look.py` | draws the second set of buttons and icons |
| `build.py` | copies the original, changes the copy, builds it with the tools of its time in DOSBox |
| `setdrv.asm`, `SVGA.BAT`, `VGA.BAT` | turn the driver on and off, from DOS |

## Building and installing

Needs `dosbox`, `nasm` and Python 3.

    make windrv WIN31=~/win31/win31      # the directory with drivers/ and core/; it is only read

leaves in `build/svga/` the driver and the programs that install it. They have to be in `C:\SVGA` of the machine:
`make card` puts them there, or, with the machine on and at the DOS prompt,

    tools/pc286ctl.py put build/svga/* C:/SVGA

Then, at the DOS prompt (Windows is expected in `C:\WINDOWS`; otherwise give its directory):

    C:\SVGA\SVGA        256 colours from the next start of Windows on
    C:\SVGA\VGA         back to the standard VGA driver

They change one line of `SYSTEM.INI`, `display.drv=` in `[boot]`; the file as it was is `SYSTEM.BAK`. Fonts, and
the "grabber" for DOS programs, stay those of VGA.

## How it works

The picture is seen as a *huge bitmap* of Windows: 307,200 bytes from physical 7B0000h in five segments of
102 lines (65,280 bytes), so that no line is split. The original's code for bitmaps in memory draws on it, and the
code for the banks of a card is gone. Colours are Windows' 20 fixed ones and 236 for programs (palettes work).

Windows takes its buttons, arrows, check boxes and the icons of messages from the display driver, and asks it first which
number to load (`GetDriverResourceID`). The driver has a second set of them, drawn by `look.py`, for
[Vela](../vela/README.md); it is used only with

    [286svga]
    look=vela

in `SYSTEM.INI`, read when Windows starts. Without that nothing changes. Sizes are the same in both sets.

Some bugs of the original showed in the tests and are corrected in the copy: text that crossed a segment had its colours
translated twice, lines lost points at the end of a segment, two entries of the colour table of a
bit block transfer were overwritten, stretching went one segment too far, and `Control` lost the function number.

## Tests

`test/` runs the driver on an emulated 286 (Unicorn) in protected mode where every segment ends where its
limit says, only 286 instructions and the two palette ports are allowed, and registers must come back as Windows
expects. Random drawing calls are compared, point by point, with the unmodified original drawing in a small bitmap.

    pip install unicorn capstone numpy
    win31/svga-driver/build.py WIN31 build/win31/new
    win31/svga-driver/build.py WIN31 build/win31/orig --original
    win31/svga-driver/test/all.sh build/win31/orig build/win31/new 40 1      # seconds for each kind, seed: under 2 minutes
    python3 win31/svga-driver/test/cost.py build/win31/orig build/win31/new  # instructions for each point

Now and then `setdib` reports `REFERENCE access`: the original reads one byte past the end of a bitmap (from
one-bit to 256 colours, at the very end of a segment). The driver has that as well.
