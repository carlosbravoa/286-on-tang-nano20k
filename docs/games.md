# Games on the board

What has been seen on the real machine, not in the simulator. A game that does not run is noted here and left at that,
unless it shows a fault of the machine that other programs could meet too: those are in `open-problems.md`.

- **Runs**: played, nothing wrong seen
- **Runs, with a patch**: the same, but not as sold: the game's files had to be changed for this machine
- **Starts**: gets into the game; not played for long
- **Faulty**: starts, with something wrong
- **Does not run**

| Game | State | Last seen on | Notes |
|---|---|---|---|
| Commander Keen 4 | Runs | (1) | |
| Lotus | Runs | (1) | arrow keys work (they need a keyboard answer as slow as a real one's) |
| Monkey Island | Runs | (1) | |
| SkyRoads | Runs | (1) | with Sound Blaster sound |
| Tyrian 2000 | Runs, with a patch | 2026-12-30, 6de82f7 | the original needs a 386: this is a copy with those instructions replaced by 286 code. Right speed with low detail and normal speed; slow with Pentium detail, as it comes. Sound Blaster effects need a build newer than v1.0.0 (v1.0.0 gives Error 253). The music in the game plays 14 % slow: the game restarts its timer at each frame of our 60 Hz screen. Its option `FLICKER` turns that off, but `TYRIAN.EXE` does not pass options on: start `FILE0001 FLICKER` (not yet tried on the board) |
| Civilization | Starts | 0bcc48a, 2026-12-29 | intro, menu, a new game begins. Needs the BIOS from 830c649 on; it hung after the intro before |
| Lemmings 2 | Faulty | df99058, 2026-12-29 | picture there twice, one above the other; the mouse pointer flickers. Did not run before, as far as remembered |
| Micro Machines 2 | Faulty | df99058, 2026-12-29 | "Invalid Opcode" when a race is started; may need a 386. Did not run before |

(1) Named in the README as running; nobody wrote down on which build. "The games work fine" was last said of 990963b
(2026-12-29), without naming them. Not tried since Mode X, SVGA and the last CPU steps came in.

Windows 3.1 (standard mode) runs; last seen on 2086d54, 2026-12-29.

To add a line: the game and its version, the state, the commit of the build, and what was seen in a few words.
