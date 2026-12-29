# Open problems

Seen on the board, written down for after the main work. Nobody has looked for the causes yet.

## Lemmings 2: the picture is there twice

Build df99058 A, mode byte 13h (mode 13h, or mode X made from it). The upper half of the screen shows the whole
picture and is steady, the lower half is a copy of it, and the mouse pointer flickers. As far as the user remembers
the game did not run at all before, so it is not known to have been right on an earlier build.

A guess, not checked: a split screen at the wrong line (CRTC line compare: registers 18h, 07h bit 4, 09h bit 6),
which starts the picture again from address 0 at mid height. `tests/modextest.asm` tries a split with 240 lines only.

## Micro Machines 2: invalid opcode when a game is started

Build df99058 A. Before, it did not run at all. It ends at the DOS prompt with FreeDOS's message:

    Invalid Opcode at 0886 0D27 0246 ...
    Invalid Opcode at E264 0D27 0082 ...
    Cannot terminate permanent FreeCOM instance

(IP, CS, flags.) The code in memory at 0D27:0871-0889 was read afterwards. It seems to be the command shell's, not the
game's, and it looks right; but the CPU was at 0886, the second byte of `test ax,ax` at 0885. Not known: whether the
game had damaged something before (the shell comes back from extended memory when a program ends), whether the game
needs a 386, or whether the CPU itself went wrong. The last one would concern every program, so first of all: try the
same with the original core (`PLAINCPU=1`). If that does it too, the changes in `rtl/cpu_fast` are not the cause.
