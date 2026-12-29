# The optimisations, and where they leave the specification

The CPU is [SPK286](https://github.com/aitorgomez-net/SPK286), which was checked against captures
from real 80286 chips. It gives the right results but takes more clocks per instruction than the
chip, so the machine has been made faster in steps. This file lists every step: what it does, what
it gained on the board, and how it departs from SPK286 and from a real 80286.

The CPU changes are patches in `rtl/cpu_fast`, applied to a copy of SPK286 when the machine is
built; `ref/SPK286` is never changed. `make bitstream PLAINCPU=1` builds the machine with SPK286
as it is. The numbers are from `tests/mbench.asm` and TOPBENCH on the board, 25.3125 MHz, on
2026-12-28; [benchmarks.md](benchmarks.md) says how they are taken.

## The tags

| Tag | Meaning |
|---|---|
| **OUT OF SPEC** | The machine does something a real 80286, or the AT around it, does not do |
| **TIMING** | Same results, registers, flags, faults and order of bus cycles as SPK286; only the number of clocks changes |
| **NOT THE CPU** | A change to the machine around the CPU (memory, video) |
| **AS THE CHIP** | The change brings SPK286 closer to what a real 80286 does |

No step changes a result, a flag or a fault of any instruction: that is checked for each one
(see "How each step was checked"). What is out of specification is timing and what happens around
a reset.

## Summary

| Step | Where | Tags | TOPBENCH | Out of spec |
|---|---|---|---|---|
| SPK286 as it is | `PLAINCPU=1` | | 43 | |
| 1. Posted writes | main | TIMING, AS THE CHIP | 46 | A reset drops a write that is still waiting |
| 2. Multiply and divide | main | TIMING, **OUT OF SPEC** | 47 | `mul` is faster than the chip |
| 3. Repeated strings | main | TIMING | 50 | no |
| 4. Between instructions | main | TIMING | 54 | no |
| 5. Write buffer | main | NOT THE CPU, **OUT OF SPEC** | 55 | Two writes become one; video can show a word late |
| 6. Shorter limit checks | main | none: same clocks | 55 | no |
| 7. Faster reads | main | TIMING, NOT THE CPU | 76, with step 8 | no |
| 8. Merged micro-operations | main | TIMING, **OUT OF SPEC** | 76 | `push` + `pop` is faster than the chip |
| 9. Rare checks in two clocks | main | TIMING | 80, with step 10 | no |
| 10. Overlapped start | main | TIMING, AS THE CHIP, **OUT OF SPEC** | 80 | `push` + `pop` takes half the chip's clocks |
| 11. Stack address without its checks | main | TIMING | same clocks | no |
| 12. Two instruction bytes at once | main | TIMING | 89, with step 16 | no |
| 13. Fetched words straight to the decoder | main | TIMING | 89, with step 16 | no |
| 14. Conditional jumps not taken | main | TIMING, **OUT OF SPEC** | 89, with step 16 | 2 clocks, 3 on the chip |
| 15. Two more rare checks | main | TIMING | 89, with step 16 | no |
| 16. Writes in one clock | main | TIMING, AS THE CHIP, **OUT OF SPEC** | 89 | `add` [si],reg takes 5 clocks, 7 on the chip |
| 17. Shorter checks for a write | main | TIMING | same clocks | no |
| 18. Address chosen early | main | none: same clocks | same clocks | no |
| 19. End of a string instruction | main | TIMING | 4 % fewer clocks in `tests/bench.asm` (simulator) | no |
| 20. Shorter test for the overlapped start | main | none: same clocks | same clocks | no |
| 21. Two quotient bits per clock | main | TIMING, **OUT OF SPEC** | `div` reg16 29 -> 21 clocks | `div` reg16 takes 21 clocks, 22 on the chip |
| 22. Shorter test for events at a start | main | none: same clocks | same clocks | no |
| 23. One-bit shifts and constants | `fast-reads` | TIMING, **OUT OF SPEC** | `shl r,1` 8 -> 2 clocks | `shl m,1` takes 5 clocks, 7 on the chip |
| 24. Operands read during the decode | `fast-reads` | TIMING, **OUT OF SPEC** | `mov sreg,r` 6 -> 4 clocks, `mov m,imm` 4 -> 3 | `inc m` takes 6 clocks, 7 on the chip |
| 25. Fewer steps in string instructions | `fast-reads` | TIMING, **OUT OF SPEC** | `rep movsw` 5 -> 4 clocks per word, `rep stosw` 3 -> 2 | `rep stosw` takes 2 clocks per word, 3 on the chip |
| 26. Writes to the 16-colour planes do not wait | `fast-reads` | NOT THE CPU, **OUT OF SPEC** | sprites in mode 0Dh 1.6 times as fast | a write waits in a buffer in front of the planes |
| 27. Memory read in order is read ahead | `fast-reads` | NOT THE CPU, **OUT OF SPEC** | reading more than the cache holds: 6.3 -> 5.0 clocks per word | an AT has no cache and reads nothing ahead |
| 28. The SDRAM is written 64 bits at a time | `fast-reads` | NOT THE CPU, **OUT OF SPEC** | large copies 6.0 -> 5.4 clocks per word, 16-colour fills 1.3 times as fast | up to four words wait in the write buffer |
| 29. What a register write writes is chosen early | `fast-reads` | PATH | no clocks: a shorter path | no |
| 30. Planes: two addresses read at once | main | NOT THE CPU, **OUT OF SPEC** | copies through the latches 1.4 times as fast | a byte is read before a program asks for it |
| 31. Shorter far pointers, segment loads and pushes from memory | `far-pointers` | TIMING | `les` 13 -> 10 clocks, `push m` 11 -> 9 | no |

Each step is built on the one before it, so each score includes the steps above it.

## Out of specification for every step

- **The clocks are not Intel's.** Some instructions take Intel's number, most still take more, and
  a few take fewer (steps 2, 8, 10, 14, 16 and 21). A program that measures time by counting instruction loops runs differently from any
  real 286. This was already so with SPK286 as it is in this machine.
- **SPK286's own checks do not apply unchanged.** Its unit tests pass only with
  `rtl/cpu_fast/unit-tests.patch`, which makes them wait for a write to end and gives them the
  new numbers of steps. From step 3 on, its `make microcode-audit` fails: the microcode is
  compiled again and its entries are at other addresses, so traces and captures that name
  microcode addresses no longer line up.
- Departures that were there before any of these steps: the 32 KB cache in front of the SDRAM,
  the 25.3 MHz clock, and the hardware task switch left out of the build (`rtl/cpu_trim`).

## 1. Posted writes: `posted-writes.patch`

**TIMING, AS THE CHIP.** In main since ff9c7a7.

SPK286 holds an instruction until its memory write has ended on the bus. With this patch the
instruction ends a clock after the bus unit has taken the write, and the write ends while the
next instruction runs. A real 80286 also overlaps its writes with execution; SPK286 does not.

- Not posted: I/O, writes while the bus is locked, and the writes of descriptors, the TSS,
  LOADALL and protected mode interrupts.
- Limits and access rights are checked before the write is taken, so no fault comes late.
- The next memory or I/O access, an interrupt acknowledge and a bus hold wait until the write is
  out: the order of bus cycles is the same as before.

| | Before | After |
|---|---|---|
| `mov` [si],reg | 10 | 8.1 |
| `push` + `pop` | 17 | 14.1 |
| `rep stosw`, per word | 7.1 | 6.1 |
| `rep movsw`, per word, in the cache | 12.2 | 10.2 |

**Out of spec:** a reset while a write is still waiting drops that write. The reset button and
the monitor's reset could already cut a write in progress.

A defect of this step, corrected in 8731ae9: a CPU shutdown (triple fault)
right after a write that waited 10 clocks or more reset the CPU before the write was out. Now
`pc286_core` starts that reset only when the bus is idle. It was seen in a simulation of the CPU
alone, never on the board.

## 2. Multiply and divide: `fast-muldiv.patch`

**TIMING, OUT OF SPEC.** In main.

SPK286 multiplies with one add per bit and divides in 32 steps. Now the multiply is one 16 by 16
multiplication in a DSP block of the FPGA, over two clocks, and the divide takes one step per bit
of the quotient: 16, or 8 for bytes. Overflow is seen before the first step.

Results, flags and divide errors are the same as SPK286's, including the flags that Intel leaves
undefined.

| | Before | After | Intel 80286 |
|---|---|---|---|
| `mul`, `imul` reg16 | 30 | 16.0 | 21 |
| `div`, `idiv` reg16 | 46 | 31.0 | 22, 25 |

With step 4 as well: `mul` 14.0, `div` 29.0.

**Out of spec:** `mul` and `imul` take fewer clocks than on the chip.

The Intel figures in this file are the 80286 column of appendix D of Randall Hyde's *The Art of
Assembly Language*, not Intel's own manual. "+n" figures there are per word, after a start of 4 or
5 clocks; a jump costs 7 to 10 clocks and a return 11 to 14, depending on what comes next.

## 3. Repeated strings: `fast-strings.patch`

**TIMING.** In main.

Fewer micro-operations in each turn of `rep movs`, `rep stos` and `rep lods`: the read or the
store counts CX itself, and the read of `movs` steps DI as it ends.

The bus cycles are the same, and so are CX, SI and DI after a fault or an interrupt in the middle
of a repeat.

| Per word | Before | After | Intel 80286 |
|---|---|---|---|
| `rep movsw`, in the cache | 10.2 | 8.2 | 4 |
| `rep movsw`, not in the cache | 11.6 | 9.7 | 4 |
| `rep lodsw`, not in the cache | 9.4 | 8.4 | 5 for one `lodsw` |
| `rep stosw`, RAM | 6.1 | 6.1 | 3 |

`rep stosw` gains nothing here: each SDRAM write has to end before the next one starts. That is
what step 5 is for.

**Out of spec:** nothing beyond what is common to every step.

## 4. Between instructions: `overlap.patch`

**TIMING.** In main.

SPK286 takes a clock for the `END` of an instruction's microcode and one more to report it
retired, before it takes the next opcode.

- The operation before `END` retires the instruction, where that operation cannot raise an event
  as it completes (flag `LAST` in the microcode ROM).
- The next opcode is taken in the clock that reports the last instruction retired, unless a trap
  or an interrupt is taken there.
- An empty prefetch queue passes on a byte as it arrives: a clock less after each jump.

| | Before | After | Intel 80286 |
|---|---|---|---|
| `nop` | 7 | 5.0 | 3 |
| `mov`, `add` reg,reg | 4 | 3.0 | 2 |
| `mov` reg,[si] | 11 | 9.0 | 5 |
| `mov` [si],reg | 8.1 | 6.1 | 3 |
| `push` + `pop` | 14.1 | 11.1 | 8 |
| `call` + `ret` | 24.6 | 21.5 | 18 to 24 |

Single-step traps, and the interrupt that must wait one instruction after `STI`, `POPF`,
`MOV SS` and `POP SS`, were compared with SPK286 on purpose: 147 bus traces, real and protected
mode, all the same.

**Out of spec:** no functional departure is known. The prefetch queue fills at other moments
than in SPK286, so a program that changes the instructions just ahead of itself can meet a
different queue. On a real 286 that depends on timing too.

## 5. Write buffer: in `rtl/sdram_bridge.sv`

**NOT THE CPU, OUT OF SPEC.** In main.

A CPU write waits in a 32-bit buffer while the SDRAM is busy, and the next write joins it if it
is to the same 32 bits: a fill or a copy needs one SDRAM write for two words. CPU reads that miss
the cache, and reads and writes by the Sound Blaster's DMA and the monitor, go after the waiting
write, so they always see it. Reads the cache answers already have it.

| | Before | After | Intel 80286 |
|---|---|---|---|
| `rep stosw`, RAM, per word | 6.1 | 4.0 | 3 |
| `rep stosw`, mode 13h screen, per word | 6.5 | 4.2 | |
| `rep stosb`, mode 13h screen, per byte | 6.8 | 4.0 | |
| `rep movsw`, not in the cache, per word | 9.7 | 9.8 | 4 |
| RAM fill | 8.3 MB/s | 12.5 MB/s | |
| Mode 13h screen fill | 8.2 ms | 5.4 ms | |

Copies gain nothing: their time goes in the reads.

**Out of spec:** an AT has no cache and no write buffer in front of its RAM. Two CPU writes can
reach the memory as one, and the video, which does not wait for the buffer, can show a word one
fetch late. No program can see either. Like any waiting write, the one in the buffer is lost on
a reset.

## 6. Shorter limit checks: `limit-checks.patch`

In main. No instruction changes, not even in clocks: this step is for the FPGA tools.
The build of step 5 met its timing by 0.057 ns only. The slowest path was the check of the table
operands of `LGDT` and the like, which waited to know whether the access was on the stack; it
never is. That check no longer waits, and the check of a stack access looks at SS alone. The worst path now
has 2.6 ns to spare. With another placement the reset of the CPU was the slowest path, so it now
comes from a register of its own.

**Out of spec:** nothing.

## 7. Faster reads: `fast-reads.patch`, and in `rtl/sdram_bridge.sv`

**TIMING, NOT THE CPU.** In main.

The cache answered two clocks after the address: one to read its memory, one to compare. The CPU
now gives the address of its next bus cycle a clock ahead, when it knows it (`next_address`,
`next_known`), and the cache starts reading then: a hit answers in the first clock. When the
address was not known ahead, the hit takes the two clocks it took before.

Two things keep this from making the clock longer:

- The address given ahead is kept in a register, after the window map, and the cache compares its
  tag with that. The answer does not wait for the address of the cycle itself.
- The address given ahead does not wait for the answer to the present cycle. If that cycle was
  looked up, it is taken to end now; if it does not (a miss), what was looked up is not used, and
  the next clock looks again.

The first build of this step, without them, reached only 21.8 MHz. With them it met the timing by
0.008 ns only, so the accesses with the slowest addresses (descriptor tables, TSS, interrupt
vectors, the stack of a call gate, task switches and `LOADALL`) are not given ahead: they take
two clocks in the cache, as before.

The word read also goes to the instruction as it arrives, not through a register first.

The simulator stops if the address given ahead is not the one that comes.

**Out of spec:** nothing beyond what is common to every step.

## 8. Merged micro-operations: `fused.patch`

**TIMING, OUT OF SPEC.** In main.

SPK286's microcode moves a value in small steps: read into a temporary, write the temporary to the
register, commit the flags. The microcode compiler now joins such steps (`FUSIONS`), after SPK286's
own checks of the sources, which are not changed:

- what is read from memory goes to its register at once (`mov`, `pop`, `lea`);
- the result of an ALU operation and its flags are written in the clock that computes them;
- the register operand, or the constant, of a memory form is read while its ModR/M byte is decoded;
- `push` reads its register itself, and a near jump works out its target as it jumps.

Every access a hit in the cache. Step 7 alone is from the simulator; step 8 was measured on the
board (df85982) as well, with the same numbers:

| | Step 6 | Step 7 | Step 8 | Intel 80286 |
|---|---|---|---|---|
| `mov` reg,[si] | 9 | 6 | 5 | 5 |
| `mov` [si],reg | 6 | 6 | 5 | 3 |
| `add` reg,[si] | 11 | 9 | 6 | 7 |
| `add` [si],reg | 13 | 10 | 7 | 7 |
| `push` + `pop` | 11 | 8 | 6 | 8 |
| `lea` | | 6 | 5 | 3 |
| `call` + `ret` | 21.5 | 17 | 14 | 18 to 24 |
| short `jmp` | 7 | 6 | 5 | 7 to 10 |
| `jz`, not taken | 4 | 4 | 3 | 3 |
| `rep movsw`, per word | 8 | 6 | 6 | 4 |

TOPBENCH on the board, steps 7 and 8 together: 76 (it was 55); memory 238 µs (360), addressing
147 (180), opcodes 139 (170), video 85 (111), 3D 124 (148).

**Out of spec:** `add` reg,[mem], `push` with `pop`, `call` with `ret` and a short `jmp` take fewer
clocks than on the chip, when the cache has what they need.

## 9. Rare checks in two clocks: `rare-checks.patch`

**TIMING.** In main.

Like step 6, this is for the FPGA tools, but it costs clocks where they matter little. Two checks
of rare instructions were in the path that every instruction ends through: the operand of `LGDT`,
`LIDT`, `SGDT` and `SIDT` against its segment's limit, and a selector against its descriptor
table. Their results now come from registers, and the operation begins a clock later: one clock
more for those instructions and for each selector loaded in protected mode. The checks and their
order are the same.

**Out of spec:** nothing beyond what is common to every step.

## 10. Overlapped start: `overlapped-start.patch`

**TIMING, AS THE CHIP, OUT OF SPEC.** In main.

The opcode of the next instruction is taken in the clock in which the last operation of the one
before completes; a real 80286 also decodes ahead. Only after operations that write registers,
arithmetic flags or memory and cannot raise an event as they complete (flag `EARLY` in the
microcode ROM). When a trap or an interrupt could be due between the two instructions, the next
one starts as before, so events are taken at the same places. Prefixes, the instructions after
`LOCK` or an `0F` opcode, and jumps are not overlapped.

Clocks, the same on the board (`tests/mbench.asm`) and in the simulator, every access a hit in
the cache:

| | Step 8 | Step 10 | Intel 80286 |
|---|---|---|---|
| `nop` | 5 | 4 | 3 |
| `mov`, `add` reg,reg | 3 | 2 | 2 |
| `add` reg,imm16 | 6 | 5 | 3 |
| `mov` reg,[si] | 5 | 4 | 5 |
| `mov` [si],reg | 5 | 4 | 3 |
| `add` reg,[si] | 6 | 5 | 7 |
| `add` [si],reg | 7 | 6 | 7 |
| `push` + `pop` | 6 | 4 | 8 |
| `lea` | 5 | 4 | 3 |
| `shl` reg,8 | 16 | 15 | 13 |

**Out of spec:** loads, ALU operations with memory, `push` and `pop` take fewer clocks than on the
chip when the cache has the data. SPK286's unit tests look at IP when an instruction is reported
retired; with this step it is already one byte ahead there, so they run with
`OVERLAPPED_START` at 0. The step itself is checked by the comparison of bus cycles and by this
project's tests.

## 11. Stack address without its checks: `stack-select.patch`

**TIMING.** In main.

For the FPGA tools only; no clock changes. The address of a stack access was chosen after two checks
that hold the access back (a real mode `push` that would wrap at offset FFFF, and the frame of an
`iret` to another privilege level). Without an access the address is not used, so it no longer
waits for them. The checks and the faults are the same.

**Out of spec:** nothing beyond what is common to every step.

## 12. Two instruction bytes at once: `byte-pairs.patch`

**TIMING.** In main.

Both bytes of a 16-bit constant or displacement are taken from the instruction queue in one clock,
if both are there: one clock less for each. `add` reg,imm16 takes 4 clocks (3 on the chip).
Not when the instruction would pass its limit of ten bytes, so that fault stays where it was.

**Out of spec:** nothing beyond what is common to every step. Five of SPK286's unit tests stop
between the two bytes, or count bytes or clocks one by one; they run with `BYTE_PAIRS` at 0.

## 13. Fetched words straight to the decoder: `direct-fetch.patch`

**TIMING.** In main.

A word fetched from memory waited a clock in a register before it went to the instruction queue.
Now it goes there in the clock of its bus cycle, and if the queue is empty, as after a jump, the
decoder sees it in that same clock. A jump taken takes 4 clocks instead of 5, `call` + `ret`
12 instead of 14 (in the simulator, with the code in the cache).

**Out of spec:** nothing beyond what is common to every step. One of SPK286's unit tests asks for
the clock that is gone; it runs with `DIRECT_FETCH` at 0.

## 14. Conditional jumps not taken: `jump-not-taken.patch`

**TIMING, OUT OF SPEC.** In main.

The overlapped start (step 10) also after a conditional jump or a `loop` that is not taken: it has
nothing left to do in its last clock. 2 clocks instead of 3.

**Out of spec:** a real 80286 takes 3 clocks for a conditional jump that is not taken.

## 15. Two more rare checks: `rare-checks-2.patch`

**TIMING.** In main.

For the FPGA tools, like step 9. The check of the stack frame of a return to an outer privilege level
(`iret`, `retf`) comes from a register, a clock later: one clock more for those returns. Whether a
selector is null, and which table it names, come from registers as the rest of its check already
did. And the access checks use the segment of the address (step 11) instead of the one that waits
for the stack's own faults. The checks and the faults are the same.

**Out of spec:** nothing beyond what is common to every step.

## 16. Writes in one clock: `same-clock-writes.patch`

**TIMING, AS THE CHIP, OUT OF SPEC.** In main.

With posted writes (step 1) an instruction went on a clock after the bus unit had taken its write. Now
it goes on in that same clock. The limit and access checks are still made before the write is
taken. Clocks in the simulator, every access a hit in the cache:

| | Step 10 | Step 16 | Intel 80286 |
|---|---|---|---|
| `mov` [si],reg | 4 | 3 | 3 |
| `add` [si],reg | 6 | 5 | 7 |
| `rep stosw`, per word | 4 | 3 | 3 |
| `rep movsw`, per word | 6 | 5 | 4 |

**Out of spec:** `add` [si],reg takes fewer clocks than on the chip when the cache has the data. Nine
of SPK286's unit tests look for the write in the clock in which the instruction ends, or for the
signal that is gone; they run with `SAME_CLOCK_WRITES` at 0. Six of them were also run with the step
on, waiting for the write to end, and passed.

## 17. Shorter checks for a write: `write-checks.patch`

**TIMING.** In main.

For the FPGA tools: with step 16 one of the two builds had only 0.18 ns to spare, all of it in the
checks in front of the end of a write. Those checks are now made for every segment and
every stack offset at the same time, and only the choice comes late. What is never a posted write no
longer waits for them. If the short check cannot tell, the write ends a clock later, as in step 1: so do the
parameters that a call gate copies to an inner stack. The full checks still decide whether
anything is written, and the faults are the same.

**Out of spec:** nothing beyond what is common to every step.

## 18. Address chosen early: `address-select.patch`

In main. The clocks and the results do not change.

For the FPGA tools: after step 17 the longest path was the address of a memory access on its way to
the cache. Which segment and offset it uses waited until it was known that the
micro-operation can go on. Now the micro-operation alone chooses them: if it cannot go on there is no access,
and the address is not used.

**Out of spec:** nothing beyond what is common to every step.

## 19. End of a string instruction: `string-end.patch`

**TIMING.** In main.

`lods`, `stos`, `movs`, `scas` and `cmps` without a repeat prefix ended with a test of the repeat that has nothing to
do, and one more clock. Now they end with that test, and the next opcode is taken in the same clock (step 10).
`outs` stays as it was, so that an interrupt which its write allows still comes before the next instruction.
Clocks in the simulator, with the data in the cache:

| | Step 18 | Step 19 | Intel 80286 |
|---|---|---|---|
| `lodsb` | 8 | 6 | 5 |
| `stosb` | 7 | 5 | 3 |
| `movsb` | 8 | 6 | 5 |
| `scasb` | 10 | 8 | 7 |
| `cmpsb` | 11 | 9 | 8 |

**Out of spec:** nothing beyond what is common to every step.

## 20. Shorter test for the overlapped start: `early-done.patch`

In main. The clocks and the results do not change.

For the FPGA tools: step 19 left one of the two builds with 0.9 ns to spare. The overlapped start (step 10) waited for
the end of any micro-operation, although only a few can be followed by the next instruction in the same clock. Now
it looks only at those.

**Out of spec:** nothing beyond what is common to every step.

## 21. Two quotient bits per clock: `fast-divide.patch`

**TIMING, OUT OF SPEC.** In main.

The divider (step 2) finds two bits of the quotient in each clock instead of one. `div` reg16 takes 21 clocks
instead of 29 in the simulator, 8-bit divisions 4 clocks less. Quotients, remainders and faults are the same.

**Out of spec:** a real 80286 takes 22 clocks for `div` reg16. One of SPK286's unit tests counts the
steps of a division; its number is adapted.

## 22. Shorter test for events at a start: `start-events.patch`

In main. The clocks and the results do not change.

For the FPGA tools: with step 21 both builds had only 0.5 and 0.7 ns to spare, on the same path. An instruction
started only if none of the possible faults of the current micro-operation was there. Most of them cannot be there in a
clock in which an instruction starts, so the start now looks only at the few that can, and at interrupts and
single step. The simulator stops if the full test would have refused a start that the short one allows. The two builds
now have 4.7 and 5.1 ns to spare.

**Out of spec:** nothing beyond what is common to every step.

## 23. One-bit shifts and constants: `one-bit-shifts.patch`

**TIMING, OUT OF SPEC.** In the branch `fast-reads`.

These instructions took more clocks than on a real 80286. Clocks in the simulator, every access a hit in the cache:

| | Before | After | Intel 80286 |
|---|---|---|---|
| Shift or rotate a register by one | 8 | 2 | 2 |
| Shift or rotate memory by one | 9 | 5 | 7 |
| `neg`, `not` of a register | 6 | 2 | 2 |
| ALU operation, register with a constant | 4 | 3 | 3 |
| `shl` reg16 by 4 | 11 | 10 | 9 |

A shift by one no longer goes to the shifter, which works a bit per clock: it is done next to the ALU, in the clock
in which the operand is read. A register form has no address to work out, so its decode ends with its ModR/M byte.

**Out of spec:** a real 80286 takes 7 clocks for a shift of memory by one, and a clock more than this core
for `push` of a constant.

## 24. Operands read during the decode: `early-operands.patch`

**TIMING, OUT OF SPEC.** In the branch `fast-reads`.

The decode of more instructions does part of what follows it: it reads both registers of an exchange, goes on to the
instruction of a group, and leaves the address to be worked out while a constant is fetched. Clocks in the
simulator, every access a hit in the cache:

| | Before | After | Intel 80286 |
|---|---|---|---|
| `mov` segment register, register (real mode) | 6 | 4 | 2 |
| `mov` register, segment register | 4 | 2 | 2 |
| `mov` memory, constant | 4 | 3 | 3 |
| `xchg` register, register | 6 | 4 | 3 |
| `xchg ax`, register; `nop` | 4 | 3 | 3 |
| `xchg` register, memory | 9 | 8 | 5 |
| `push` memory | 12 | 11 | 8 |
| `inc`, `neg` memory | 7 | 6 | 7 |
| `cmp` memory, constant | 6 | 5 | 6 |

The second reviewer found an error in the first version of this step that no test had shown: a segment register loaded
with a bad selector in protected mode could lose its exception if an interrupt was waiting. It is corrected, and
`tests/cputrace/segments.py` was added for it: it found the error in 6 programs of 6.

**Out of spec:** `inc`, `dec`, `neg` and `not` of memory, `cmp` of memory with a constant, `mul` reg8 and `push` of a segment
register take a clock less than on a real 80286.

## 25. Fewer steps in string instructions: `string-steps.patch`

**TIMING, OUT OF SPEC.** In the branch `fast-reads`.

The store of `movs`, `stos` and `ins` is also the test for the end of the repeat, and without a repeat prefix the test
for CX = 0 at the beginning is left out. Clocks in the simulator, every access a hit in the cache:

| | Before | After | Intel 80286 |
|---|---|---|---|
| `rep movsw`, per word | 5 | 4 | 4 |
| `rep stosw`, per word | 3 | 2 | 3 |
| `movs` | 6 | 4 | 5 |
| `stos` | 5 | 2 | 3 |
| `lods` | 6 | 5 | 5 |
| `scasb`, `cmpsb` | 8, 9 | 7, 8 | 7, 8 |

On the board a long fill still takes the time that the SDRAM needs, 4 clocks per word (step 5).

**Out of spec:** `rep stosw`, `movs` and `stos` take a clock less than on a real 80286.

## 26. Writes to the 16-colour planes do not wait: in `rtl/ega_planes.sv`

**NOT THE CPU, OUT OF SPEC.** In the branch `fast-reads`.

In the EGA and VGA 16-colour modes the CPU waited for the SDRAM at every byte it wrote. Now a write is worked out as
it comes, with the latches and the registers of that moment, and waits in a buffer while the CPU goes on. A read of
the planes goes after the write that waits. The first version had a buffer of two bytes in distributed RAM; with step
28 it is one word (two bytes of each plane) in registers, and goes to the SDRAM in one write. `tests/egabench.asm` in
the simulator with `--waits 3`, the delay of the real controller, clocks without the boot:

| 20 times | Before | Step 26 | With step 28 |
|---|---|---|---|
| Sprites, plane by plane | 2.22 M | 1.40 M | 1.17 M |
| Fill of 4000 words | 1.32 M | 1.00 M | 0.75 M |
| Copy of 8000 bytes through the latches | 2.96 M | 2.65 M | 2.64 M |
| Vertical lines, a read and a write for each point | 2.34 M | 2.03 M | 2.03 M |

Checked with the old and the new modules on the same random accesses (18 runs of 200,000, three SDRAM speeds): the
same values read and the same planes at the end.

**Out of spec:** the write reaches the planes some clocks after the CPU has done it, so the picture can show it one
fetch late. No program can see it: a read waits for it.

## 27. Memory read in order is read ahead: in `rtl/sdram_bridge.sv`

**NOT THE CPU, OUT OF SPEC.** In the branch `fast-reads`.

When two lines of the cache (16 bytes) after each other were not there, the next one is fetched as soon as the CPU
begins with the one before it and nothing else wants the SDRAM. It helps copies of more than the 32 KB of the cache,
like that of a picture made in RAM. `tests/copybench.asm` in the simulator, 64 KB, clocks per word
(with the simulator's default SDRAM delay, one clock less than the real one; the table of step 28 has the real one):

| | Before | After |
|---|---|---|
| `rep movsw`, RAM to RAM or to the screen of mode 13h | 6.1 | 5.4 |
| `rep lodsw` | 6.3 | 5.3 |
| `rep lodsw` backwards | 6.3 | 6.3 |

A line that the CPU writes to while it is on its way is not kept. The first version fetched a line twice if the CPU
already waited for it, and a write could then be lost from the cache: `tests/bridge_test.cpp` found it (6 runs of 48).
Corrected, 168 runs of 2 million clocks at seven speeds of the SDRAM are right, and the simulator stops if a write
comes in the clock in which a line is kept.

**Out of spec:** more of the memory's time is used, and lines are read that no program asked for. No program can see it.

## 28. The SDRAM is written 64 bits at a time: `rtl/sdram_bridge.sv`, `rtl/board/sdram_nestang.v`

**NOT THE CPU, OUT OF SPEC.** In the branch `fast-reads`.

The write buffer of step 5 held 32 bits, and each of its writes takes the SDRAM 5 clocks. Now it holds the 8 bytes of
one address, and the controller writes both words in one opened row: 6 clocks. Clocks per word, 64 KB, `--waits 3`:

| | Step 26 | Step 27 | Step 28 |
|---|---|---|---|
| `rep movsw` | 6.34 | 5.96 | 5.40 |
| `rep lodsw` | 6.25 | 5.00 | 5.00 |
| `rep stosw` | 2.74 | 2.74 | 2.63 |

On the board (MBENCH, step 27 -> 28): `rep stosb` to mode 13h 27 % faster, `rep movsw` to it 9 %, copies in RAM 6 %.
`rep stosb` to the 16-colour planes became 19 % slower (8.6 -> 10.2 clocks per byte): the buffer of the planes holds one
word, so each second byte waited for the byte before it. Corrected after that: a low byte waits up to 6 clocks for its
high byte, and both go in one write (10.2 -> 6.7 clocks per byte on the board; 8.6 with step 27). It waits only if the
access before it was a write too: else masked writes and latch copies, which read before each write, lose 5 to 10 %. A file of 1 MB copied three times on the card compared equal.

To hold the write back until its 8 bytes are full was tried: `rep stosw` 2.15, but `rep movsw` 5.65. Not kept.

The controller was tested against a model of the SDRAM chip that checks its rules (200,000 random accesses, 0 wrong,
0 rules broken; `tests/sdram_test.sv`), the bridge with `tests/bridge_test.cpp` (228 runs, 0 wrong), and both with the
planes in `tests/memory_test.cpp`. The reviewer who wrote that one found an error of step 26: a reset of the CPU alone,
in the clock after the first of a word write to the planes, left the next write there with an old low byte. Corrected.

**Out of spec:** as step 5: a write reaches the memory later, and no program can see it.

## 29. What a register write writes is chosen early: `write-choice.patch`

**PATH.** In the branch `fast-reads`. Nothing changes in clocks or results.

The choice of the register and of its new value waited for the completion of the memory access (in the DI step of
`movs`) and for the checks of a descriptor (`lar`, `lsl`, `pop` of a segment register). Now only the write enable
waits for them. In the simulator an alarm compares each register write with the old choice.

## 30. Planes: two addresses read at once: `rtl/ega_planes.sv`, `rtl/sdram_bridge.sv`

**NOT THE CPU, OUT OF SPEC.** It works for the 16-colour modes and for mode X.

A read of the planes was one SDRAM read for each byte. Now a word, or a byte that goes on where the read before ended,
fetches two addresses in one opened row (7 clocks instead of 5 + 5). The second one is kept and answers the next read,
also while a write still waits. A write to it throws it away. A read that does not go on from the last one fetches one
address as before, so single masked bytes pay nothing. The planes also take the answer in the clock in which it comes,
not from a register a clock later. `tests/egabench.asm`, `--waits 3`, clocks per byte (per word in the last row):

| | Before | After |
|---|---|---|
| Copy through the latches | 16.5 | 11.9 |
| Masked bytes in order (read, write) | 20.4 | 18.2 |
| `rep lodsb` | 12.2 | 10.0 |
| `rep lodsw` | 18.5 | 14.2 |
| Sprites, plane by plane (M clocks) | 2.35 | 2.15 |
| Vertical lines, a read and a write for each point (M clocks) | 4.06 | 3.91 |

Checked with the old and the new module on the same random accesses (24 runs, runs in order and random ones), with
`tests/memory_test.cpp` (24 runs) and the controller's two-word read in `tests/sdram_test.sv`.

On the board (`tests/mbench.asm`, clocks per byte, the build before against the build after): copy through the latches
21.8 -> 16.1, `rep lodsb` 14.0 -> 10.6, masked bytes 23.9 -> 20.3 to 20.9, byte fill 6.7 -> 6.4. **These lines move by themselves:** two files,
loaded nine times in all, gave two or three values each for some lines, up to 12 % apart (7660 or 7880 for the masked bytes, once
5584 instead of 6064 for the copy), and the same value within one load. What the lines meet at the same moment, the reads for the screen or
the refresh, seems to have another phase at each start; it is not proven which. One MBENCH run cannot show a difference below that.

**Out of spec:** a byte is read that the program may never ask for. No program can see it: the latches change only when
the CPU reads.

## 31. Far pointers, segment loads and pushes from memory: `far-pointers.patch`

**TIMING.** In the branch `far-pointers`. On the board `les` takes 3 clocks less (MBENCH).

`les` and `lds` put the offset away and fetched it back; it now waits in the second temporary. The step that went on to
the second word is part of the first read (also in `bound` and in far calls and jumps through memory). `push` of a word
in memory has its own routine; it went through the one for near calls and jumps. In real mode the next instruction starts in
the clock in which DS or ES is loaded. SS is left as it was: its load holds interrupts back for one instruction.

| Clocks | Before | After | Intel |
|---|---|---|---|
| `les dx,[bx+20h]` | 13 | 10 | 7 |
| `push word [bx]` and `add sp,2` | 11 | 9 | 8 |
| `mov es,[bx+20h]` | 7 | 6 | 5 |
| `mov es,cx` | 4 | 3 | 2 |
| `push es` and `pop es` | 7 | 6 | 8 |

New random programs, `tests/cputrace/pointers.py`: these instructions with operands at odd addresses and at the end of the
segment, in real and in protected mode, also with an interrupt always due.

## How each step was checked

| Check | 1 | 2 | 3 | 4 | 5 | 6 | 7, 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 | 28 | 29 | 30 | 31 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| SPK286's unit tests, adapted (136) | pass | pass | pass | pass | - | pass | pass | pass | with the step off | pass | pass, five with the step off | pass, one with the step off | as step 10 | pass | pass, nine with the step off | as step 16 | as step 16 | as step 10 | as step 10 | pass | pass | pass | with 25 | pass | - | - | - | pass | - | pass |
| This project's `tests/run.py` (24) | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | with 25 | pass | pass | pass | pass | pass | pass | pass |
| Bus cycles equal to SPK286's on random programs | yes | yes | yes | yes | - | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | with 25 | yes | - | - | - | yes | - | yes |
| Code read by a second reviewer | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | no | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes, one error corrected | yes | with 28 | with 28 | yes, one error corrected | no | no | no |
| Timing met in the Gowin build | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | with 16 | yes | yes | yes | yes | yes | yes, 0.5 ns to spare | yes | with 25 | with 25 | yes | with 27 | yes, 0.1 ns to spare | with 29 | yes, 0.4 ns to spare | yes | yes, 0.4 ns to spare |
| FreeDOS with HIMEM boots on the board | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | with 22 | with 22 | with 22 | yes | with 25 | with 25 | yes | with 27 | yes | with 29 | yes | yes | yes |
| `tests/cputest.asm` on the board | - | - | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | pass | with 22 | with 22 | with 22 | pass | with 25 | with 25 | pass | with 27 | pass | with 29 | pass | pass | pass |
| Windows 3.1 and games on the board | yes | with 8 | with 8 | with 8 | with 8 | with 8 | yes | with 10 | yes | yes | yes | yes | yes | yes | yes | with 22 | with 22 | with 22 | with 22 | with 22 | yes | with 25 | with 25 | yes | with 27 | yes | not yet | not yet | not yet | not yet |

Open: the two clock dividers in `rtl/board/tang_top.sv` (CPU and SDRAM clock) must leave reset on the same edge of the fast
clock. One register releases both, but Gowin's timing analysis does not cover the way to their RESETN pins, so nothing proves it.
No fault has been seen.

*Civilization* hung after its intro on the board with step 25 (timer interrupts running, picture still). No step was the
cause: the game writes 1 to the BIOS's byte 0040:0040, which counts down to the stop of the floppy motor, and waits until it changes
(https://forums.civfanatics.com/threads/civ-1-dos-freezes-after-intro.625227/), and this project's BIOS did not count it. Now INT 08h
does, on every tick and also from 0, as on an AT (`tests/motortest.asm`). The game itself has not been tried again yet.

The third row can be repeated with `tests/cputrace/compare.py`. The first three rows were run by
the author of the changes in the simulator; the rest on the build
machine and the board. "-" is not run, or does not apply.

A step that is added goes in this file, with its tags, before it is merged.
