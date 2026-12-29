# How fast is it?

Measured on the board on 2026-12-28 and 29, CPU clock 25.3125 MHz. In short: its TOPBENCH score is
96 with all its steps (v1.0.0), above every real 286 in the table: 50 at 20 MHz, 64 overclocked to 27.2 MHz. It is
ahead of that one in every part of the test, by 2 % in memory and by a quarter to a third in the other CPU parts.

"Before" is the CPU as it is in SPK286 (`PLAINCPU=1`); "now" is with posted writes
(`rtl/cpu_fast`): a memory write no longer holds the CPU.

"Steps 1 to 16" is it with those steps of [optimizations.md](optimizations.md) (17 and 18 change no clocks); main today has 22,
and of the instructions below only `div` and `idiv` differ: 21 clocks with a 16-bit register.
"Steps 1 to 6" is it before the faster reads. Their clocks per instruction are in that file. The other
tables here still show only "before" and "now".

## TOPBENCH, against real machines

[TOPBENCH](https://github.com/MobyGamer/TOPBENCH) 0.40c (it calls itself 0.40b), `topbench /i`.
Before: three runs gave the same score, and times within 1 µs. Now: one run. The last row is
the CPU with steps 1 to 10 of [optimizations.md](optimizations.md), one run; its clocks per instruction
are there too. The other machines
are from the database in its repository. Times are in µs: less is better.

| Machine | Score | Memory | Opcodes | Addressing | Video | 3D games |
|---|---|---|---|---|---|---|
| IBM AT, 6 MHz | 11 | 1245 | 542 | 705 | 1477 | 526 |
| IBM AT, 8 MHz | 13 | 923 | 397 | 514 | 1470 | 388 |
| Compaq Deskpro 286, 12 MHz | 22 | 623 | 268 | 346 | 800 | 264 |
| 286-16 clone | 36 | 393 | 204 | 266 | 317 | 195 |
| Biostar clone, 16 MHz | 42 | 393 | 152 | 183 | 290 | 162 |
| This machine, before | 43 | 412 | 204 | 237 | 163 | 191 |
| **This machine, now** | **46** | **396** | **196** | **207** | **138** | **186** |
| M216, 20 MHz | 50 | 316 | 165 | 204 | 171 | 134 |
| **This machine, steps 1 to 6** | **55** | **360** | **170** | **180** | **111** | **148** |
| Overclocked 286, 27.2 MHz | 64 | 226 | 115 | 148 | 184 | 96 |
| **This machine, steps 1 to 10** | **80** | **238** | **129** | **140** | **86** | **115** |
| **This machine, steps 1 to 16** | **89** | **227** | **119** | **134** | **72** | **108** |

With steps 1 to 22 the score is one point higher, but on another card setup. On 2026-12-29 the Windows 3.1 setup
replaced the HIMEM.SYS that the card boots with, and since then the same build scores two points less. Both
builds on the card as it is now:

| | Score | Memory | Opcodes | Addressing | Video | 3D |
|---|---|---|---|---|---|---|
| Steps 1 to 18 (`71adb56`), 2 runs | 87 | 231 | 120 | 133-135 | 76 | 107-108 |
| Steps 1 to 22 (`990963b`), 4 runs | 88 | 231 | 118 | 134 | 76-77 | 105 |
| Steps 1 to 25 (`9829578`), 2 runs | 94 | 227 | 108-109 | 133-135 | 67 | 94-95 |
| Steps 1 to 27 (`2f30e93`), 2 runs | 95 | 222 | 86-87 | 92-94 | 67 | 72 |
| Steps 1 to 29 (`28eddbf`), 2 runs | 95 | 222 | 87 | 91 | 65 | 71 |
| The same with mode X (`fbfe2d8`) | 96 | 222 | 86 | 91 | 65 | 71 |
| Steps 1 to 31, SVGA, data rotate (`2086d54`), 1 run | 96 | | | | | |

Step 27 reads memory ahead, and a program's code is read in order as well: that is why the opcode parts gain from it.

The figures in the table above are from before that change: compare new ones only with these rows. Why another
HIMEM.SYS costs two points was not looked into; it can move the address at which programs are loaded.

## Clocks per instruction

From `tests/mbench.asm`, one run each: 100 copies in a row, 200 times, code and data in the cache. The
Intel column was written from memory: check it against the 80286 manual before relying on it.

| Instruction | Before | Posted writes | Steps 1 to 16 | Intel 80286 |
|---|---|---|---|---|
| `nop` | 7 | 7 | 4 | 3 |
| `mov`, `add` reg,reg | 4 | 4 | 2 | 2 |
| `add` reg,imm16 | 7 | 7 | 4 | 3 |
| `mov` reg,[si] | 11 | 11 | 4 | 5 |
| `mov` [si],reg | 10 | **8** | 3 | 3 |
| `add` reg,[si] | 13 | 13 | 5 | 7 |
| `add` [si],reg | 17 | **15** | 5 | 7 |
| `push` + `pop` | 17 | **14** | 4 | 8 |
| `lea` reg,[bx+di+2] | 8 | 8 | 4 | 3 |
| `shl` reg,8 | 19 | 19 | 15 | 13 |
| `mul` reg16 | 30 | 30 | 14 | 21 |
| `div` reg16 | 46 | 46 | 29 | 22 |
| `call` + `ret` | 26.6 | **24.6** | 11.5 | about 22 |
| `rep stosw`, per word | 7.1 | **6.1** | 3 | 3 |
| `rep lodsw`, per word (not in the cache) | 9.4 | 9.4 | - | 4 |
| `rep movsw`, per word (in the cache) | 12.2 | **10.2** | 5 | 4 |
| `rep movsw`, per word (not in the cache) | 13.5 | **11.6** | - | 4 |

The memory is not the main limit: a cache miss costs about 10 clocks, and block copies are
nearly as slow from the cache. The clocks go in the CPU core, most of all in memory
instructions and the repeated string ones. This paragraph is about the first two columns: with steps 1
to 16 of [optimizations.md](optimizations.md) many instructions take Intel's clocks or fewer.

## Throughput

| | Before | Now |
|---|---|---|
| RAM fill (`rep stosw`) | 7.2 MB/s | 8.3 MB/s |
| RAM copy (`rep movsw`) | 3.8 MB/s | 4.4 MB/s |
| Mode 13h screen fill | 6.4 MB/s, 9.9 ms a screen | 7.8 MB/s, 8.2 ms |
| Mode 13h screen copy from RAM | 3.6 MB/s, 17.7 ms a screen | 4.1 MB/s, 15.5 ms |
| SD card, INT 13h reads of 16 KB | about 570 KB/s | the same |

## Doing it again

    nasm -f bin tests/mbench.asm -o MBENCH.COM
    tools/pc286ctl.py put MBENCH.COM TOPBENCH.EXE DATABASE.INI C:/BENCH
    tools/pc286ctl.py type 'cd \\bench\rmbench > out.txt\r'      # some 10 seconds
    tools/pc286ctl.py get C:/BENCH/OUT.TXT .
    tools/pc286ctl.py type 'topbench /i\r'

The head of `tests/mbench.asm` says how to turn its counts into clocks. Do not kill
`pc286ctl.py` in the middle of a transfer: the monitor can be left waiting for the rest of a
block, and takes what is sent next as data for the machine's memory.
