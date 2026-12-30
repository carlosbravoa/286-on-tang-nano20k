# Open problems

Written down, not being worked on. Reports about games are here to find faults of the machine that other programs could
meet too, not to make each game run.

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

(IP, CS, flags.) The code read at 0D27:0871-0889 afterwards looks like the command shell's and is intact, but that says
little: it was read when the prompt was back, and the shell very likely makes room for a program and is loaded again
after it. What was there at the crash is not known. The game may simply need a 386: its menus run and it fails when a
race starts, and its manual speaks of 486 and Pentium machines only. The bytes at the address at the moment of the
crash would tell (66h, 67h, 0Fh 80h-BFh: 386 code). No sign so far that the CPU is wrong.

## Windows 3.1: the MS-DOS prompt ends Windows

Build 2b8d816 A, 2026-12-30, standard mode, FreeDOS with FreeCOM 0.85a. Opening the MS-DOS icon gives a plain DOS prompt, Windows is gone:

    Invalid Opcode at 0158 0DCC 0203 CB00 063F 0C2D ...
    Invalid Opcode at 020E CB00 0206 DB87 DB87 DB87 ...

With the standard VGA driver it is the same, and there the machine stood still ("System halted").

Very likely FreeDOS and not this machine: others report "Invalid Opcode" for the same step
([issue 58](https://gitlab.com/FreeDOS/issue-reporting/-/issues/58)), and a FreeDOS developer wrote in 2006 that DOS boxes in standard
mode work once SHARE is loaded ([request 29](https://sourceforge.net/p/freedos/feature-requests/29/)). To try: `SHARE`, then `WIN`.

A valid instruction (`test ax,ax`) stands at 0DCC:0158 afterwards, but that is the shell, loaded again. While a program runs its
memory belongs to that program (the stack pointed into WIN.COM's), so what was executed is not known. The same holds for
Micro Machines 2 above.

## Three undocumented instruction forms stop the CPU

Found in the simulator, in SPK286 as it is and so also with `rtl/cpu_fast`. The CPU neither runs them nor raises INT 6:
it stands still until a reset. A 286 is believed to run them as twins of the usual ones (not checked on a real one):

| Bytes | Should be |
|---|---|
| `82 /n ib` | `80 /n ib` |
| `C0 /6 ib` (`D0 /6` too; `C1`, `D1`-`D3` not tried) | `/4`, shift left |
| `F6 /1 ib` (`F7 /1` not tried) | `/0`, TEST |

Assemblers and compilers do not make them, so few programs should have them. No program is known to stop here.
