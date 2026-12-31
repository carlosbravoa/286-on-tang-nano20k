# Tyrian 2000 on an 80286

Tyrian 2000 needs a 386. `tyrian286.py` makes a copy of your own game that runs on a 286. **No part of the game is here**, and
your original is not changed.

    python3 tyrian286.py /path/to/your/tyrian TYRIAN

Needs Python 3 and `nasm` with its `ndisasm`. Copy the directory `TYRIAN` to the machine, for this one with
`tools/pc286ctl.py put` or through `dos-disk/`. Start `SETUP.EXE` once, then `TYRIAN.EXE` (`TYRIAN2K.EXE` in version 1.0). It needs
an XMS driver: HIMEM.SYS or FDXMS286.SYS (the latter is on our card image).

In SETUP choose:

| | |
|---|---|
| Music | FM Sound |
| Sound effects | SoundBlaster, DMA 1 (bitstream v1.1.0 or newer: v1.0.0 gives "Error 253") |
| Game detail | Low: it comes set to Pentium, which is slow |

In the game, set the speed to Normal.

## What it changes

The game is 16-bit code for Borland's protected mode and uses only a few 386 instructions.

- `FILE0001.EXE` (the game) and `SETUP.EXE`: 32-bit copies and fills become 16-bit ones, long conditional jumps become a short and a long jump.
- `DPMI16BI.OVL`: Borland's memory manager refuses 286 boards that it does not know. They are now taken for the usual kind.
- The game's own option `FLICKER` is on from the start. Without it the game waits for the screen at each frame and then restarts the
  timer of the music, which plays 14 % slow on a 60 Hz screen like ours. (Typed after `TYRIAN` the option does nothing: `TYRIAN.EXE` does not
  pass it on.)
- `FILE0001.EXE`: background tiles with holes (platforms, edges of the terrain) are drawn by runs of points (`tiles.asm`). The game copies
  a tile without holes at once, but looks at each point of any other: 9 to 13 clocks for each on our machine. When a level is loaded, those
  of the two upper layers now get a second form, "skip so many, copy so many", in 128 KB of extended memory; without that
  memory the game draws them as before.

If a file is not what the program expects, it stops.

## Tiles by runs: what was measured

72 real tiles in the simulator with the board's cache and memory: 4 to 5 times as fast, the same picture. With the maps of the levels that
gives, for the backgrounds alone and the busiest screen of each layer added up (a frame has 29 ms at normal speed):

| Episode, level | Before | By runs |
|---|---|---|
| 5, 3 | 57 ms | 14 ms |
| 1, 16 | 56 ms | 18 ms |
| 4, 13 | 54 ms | 20 ms |
| 2, 2 | 47 ms | 25 ms |

These are estimates; **the new drawing has not been on the board yet**. The game's own routines before and after the change, in an emulated CPU, on 70
levels and on made-up tiles, in the GOG version and version 1.0: 6720 pictures, none different, also without the extra memory.
In DOSBox-X with `cputype=286` demos of both versions run and look right.

## What has been tried

| | |
|---|---|
| GOG version, on the board | plays at the right speed, with music and effects (2026-12-30; there with `FILE0001 FLICKER`, before the option was built in). Slower where large platforms fill the picture |
| GOG version, DOSBox-X with `cputype=286` | intro, menus, demo levels, SETUP |
| Version 1.0 (1999), DOSBox-X with `cputype=286` | intro, menu, demo levels, SETUP |

Not tried: a real 286, playing it through to the end.
