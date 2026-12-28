# How fast is it?

Measured on the board on 2026-12-28, CPU clock 25.3125 MHz. In short: it performs like a real
286 at about 16 MHz, with faster video than any 286 in the TOPBENCH database.

## TOPBENCH, against real machines

[TOPBENCH](https://github.com/MobyGamer/TOPBENCH) 0.40c (it calls itself 0.40b), `topbench /i`.
Three runs gave the same score, and times within 1 µs. The other machines are from the database
in its repository. Times are in µs: less is better.

| Machine | Score | Memory | Opcodes | Addressing | Video | 3D games |
|---|---|---|---|---|---|---|
| IBM AT, 6 MHz | 11 | 1245 | 542 | 705 | 1477 | 526 |
| IBM AT, 8 MHz | 13 | 923 | 397 | 514 | 1470 | 388 |
| Compaq Deskpro 286, 12 MHz | 22 | 623 | 268 | 346 | 800 | 264 |
| 286-16 clone | 36 | 393 | 204 | 266 | 317 | 195 |
| Biostar clone, 16 MHz | 42 | 393 | 152 | 183 | 290 | 162 |
| **This machine, 25.3 MHz** | **43** | **412** | **204** | **237** | **163** | **191** |
| M216, 20 MHz | 50 | 316 | 165 | 204 | 171 | 134 |
| Overclocked 286, 27.2 MHz | 64 | 226 | 115 | 148 | 184 | 96 |

## Clocks per instruction

From `tests/mbench.asm`, one run: 100 copies in a row, 200 times, code and data in the cache. The
Intel column was written from memory: check it against the 80286 manual before relying on it.

| Instruction | Here | Intel 80286 |
|---|---|---|
| `nop` | 7 | 3 |
| `mov`, `add` reg,reg | 4 | 2 |
| `add` reg,imm16 | 7 | 3 |
| `mov` reg,[si] | 11 | 5 |
| `mov` [si],reg | 10 | 3 |
| `add` reg,[si] | 13 | 7 |
| `add` [si],reg | 17 | 7 |
| `push` + `pop` | 17 | 8 |
| `lea` reg,[bx+di+2] | 8 | 3 |
| `shl` reg,8 | 19 | 13 |
| `mul` reg16 | 30 | 21 |
| `div` reg16 | 46 | 22 |
| `call` + `ret` | 26.6 | about 22 |
| `rep stosw`, per word | 7.1 | 3 |
| `rep lodsw`, per word (not in the cache) | 9.4 | 4 |
| `rep movsw`, per word (in the cache) | 12.2 | 4 |
| `rep movsw`, per word (not in the cache) | 13.5 | 4 |

The memory is not the main limit: a cache miss costs about 10 clocks, and block copies are
nearly as slow from the cache. The clocks go in the CPU core, most of all in memory
instructions and the repeated string ones.

## Throughput

| | |
|---|---|
| RAM fill (`rep stosw`) | 7.2 MB/s |
| RAM copy (`rep movsw`) | 3.8 MB/s |
| Mode 13h screen fill | 6.4 MB/s, 9.9 ms a screen |
| Mode 13h screen copy from RAM | 3.6 MB/s, 17.7 ms a screen |
| SD card, INT 13h reads of 16 KB | about 570 KB/s |

## Doing it again

    nasm -f bin tests/mbench.asm -o MBENCH.COM
    tools/pc286ctl.py put MBENCH.COM TOPBENCH.EXE DATABASE.INI C:/BENCH
    tools/pc286ctl.py type 'cd \\bench\rmbench > out.txt\r'      # some 10 seconds
    tools/pc286ctl.py get C:/BENCH/OUT.TXT .
    tools/pc286ctl.py type 'topbench /i\r'

The head of `tests/mbench.asm` says how to turn its counts into clocks. Do not kill
`pc286ctl.py` in the middle of a transfer: the monitor can be left waiting for the rest of a
block, and takes what is sent next as data for the machine's memory.
