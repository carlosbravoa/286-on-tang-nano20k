# A faster SPK286

Patches for SPK286 (made on commit f1e4089, MIT). `make` copies it to `build/cpu_fast`, applies
them there and makes the microcode again with SPK286's own compiler (Python); `ref/SPK286` is not
changed. `PLAINCPU=1` builds without them.

## Posted writes: `posted-writes.patch`

The CPU goes on a clock after the bus unit has taken a memory write, as a real 286 does, and
does not wait for the write to end.

- `spk286_operand.sv`: a posted write completes a clock after it is accepted. Limits and access
  rights are checked before that, as always, so no fault comes late.
- `spk286_biu.sv`: a posted write gives no response. The next access waits until the bus unit is
  free: the accesses and their order are the same as before.
- `spk286.sv`: the parameter `POSTED_WRITES`, and which writes are posted: not I/O, not while the
  bus is locked, and not those of descriptors, TSS, LOADALL and protected mode interrupts.

## Multiply and divide: `fast-muldiv.patch`

Only `spk286_muldiv.sv`; results, flags and divide errors are the same as before, those of the
80286's byte `idiv` overflow included.

- Multiply: the FPGA's multiplier in two clocks, not one bit per clock. `mul` reg16 takes 16
  clocks in the simulator (it was 30; Intel's takes 21).
- Divide: one step per bit of the quotient, 16 or 8, not always 32. Overflow is seen before the
  first step. `div` reg16 takes 31 clocks (it was 46; Intel's takes 22).

## Repeated strings: `fast-strings.patch`

Fewer micro-operations in each turn of the loop; the bus cycles, and SI, DI and CX after a fault
or an interrupt, are the same as before.

- The read or the store of a turn counts CX itself: `REPEAT_COUNT` is no longer a step of its own.
- `READ_STRING_MOVE`, a new micro-operation, reads for `movs` and steps DI as the read ends.

Clocks per word in the simulator, memory answering in two clocks: `rep movsw` 8 (it was 10),
`rep stosw` 4 (5), `rep lodsw` 7 (8). SPK286's `make microcode-audit` does not pass with this patch:
it wants every entry of the microcode at its old address.

## Between instructions: `overlap.patch`

SPK286 takes a clock for the `END` of the microcode, and one more to report the instruction
retired, before it takes the next opcode.

- The microcode ROM marks the operations that come just before an `END` (flag `LAST`): the
  instruction retires with them. Only operations that cannot raise an event as they complete are
  marked (`LAST_OPERATIONS` in the compiler): with `INT`, or a repeated string, retiring at once
  would end the event itself.
- The next instruction starts in the clock that reports the last one retired, if no trap or
  interrupt is taken there.
- An empty prefetch queue shows an arriving byte at once: a clock less after each jump.

Clocks in the simulator, memory answering in two clocks: `mov` reg,reg 3 (it was 4), `mov` reg,[si]
8 (10), `mov` [si],reg 6 (8), `push` + `pop` 11 (14), short `jmp` 7 (9), `call` + `ret` 21.5 (24.5).

## Shorter paths: `limit-checks.patch`

No clock is saved: the same results are ready earlier in the clock, so the FPGA tools meet the
timing with room. The check of an access against its segment's limit waited until the microcode had
told which segment serves it. Now the check of the stack looks at SS alone, only the last choice
waits, and the checks of the table operands (`LGDT` and the like) do not wait at all. With
`execute_enable` at 0, which this machine never does, these checks look at the segment of the
instruction and not at the one that the debug port reads.

## Faster reads: `fast-reads.patch`

- `spk286_biu.sv`: gives the address of the next bus cycle a clock ahead (`next_address`, and
  `next_known` when it is sure), and passes the word read straight to the operand (`FAST_READS`).
  `expect_ready` comes from a register and tells whether the present cycle is likely to end now:
  the address given ahead goes by it, and not by `ready`, which comes late in the clock.
- `spk286_fetch.sv`, `spk286_operand.sv`: tell the bus unit what comes next.

`plain.patch` adds only the two outputs to SPK286 as it is, for `PLAINCPU=1`: they give the
address of the cycle that is waiting.

## Merged micro-operations: `fused.patch`

- `compile_microcode.py`: `FUSIONS` lists the sequences that become one operation. They are replaced
  after the checks of the sources, and never across a branch target.
- `spk286_micro_executor.sv`: the new operations. A merged operation has its effects only as it
  completes, so a fault leaves the registers and flags as before.
- `spk286_registers.sv`: a second write port for SP alone, for `pop`.

Clocks per instruction before and after are in `docs/optimizations.md`.

## Rare checks in two clocks: `rare-checks.patch`

`spk286_micro_executor.sv` only. The limit check of the table operands (`LGDT` and the like) and the
check of a selector against its table are taken from registers, a clock after the operation has its
operand; nothing of the operation starts before.

## Overlapped start: `overlapped-start.patch`

- `compile_microcode.py`: `EARLY_OPERATIONS`, one more flag in the microcode ROM: the last operations
  that let the next opcode in as they complete.
- `spk286.sv`: `chain_start` says when; the parameter `OVERLAPPED_START` turns it off.
- `spk286_microsequencer.sv`: goes from the last operation to the next instruction's first with no
  clock between. The instruction context, the operand decoder and the executor start again at
  that edge.

## Stack address without its checks: `stack-select.patch`

`stack_select` is `stack_request` without the two faults that hold it back. Only the address uses it;
the request, the checks and the faults use `stack_request` as before.

## Two instruction bytes at once: `byte-pairs.patch`

The prefetch queue also shows its second byte (`consume_second`) and can give two (`consume_two`).
`spk286_operand_decode.sv` takes a 16-bit displacement so, `spk286_micro_executor.sv` a 16-bit
constant; the instruction pointer and the instruction's byte count go up by two. The parameter
`BYTE_PAIRS` turns it off.

## Fetched words straight to the decoder: `direct-fetch.patch`

`spk286_fetch.sv` shows a word in the clock in which its bus cycle ends, if its response slot is empty,
and keeps it in the slot only if the queue does not take it. The parameter `DIRECT_FETCH` turns
it off.

## Conditional jumps not taken: `jump-not-taken.patch`

`spk286.sv`: `chain_start` is also allowed as `REDIRECT_REL` completes with `branch_taken` at 0.

## Two more rare checks: `rare-checks-2.patch`

`iret_outer_checked_q`: the outer frame's range is taken from a register and nothing is read before.
`descriptor_checked_null_q` and `descriptor_checked_ti_q` go with the registers of
`rare-checks.patch`. In `spk286.sv` the access checks use `address_segment` and `stack_select`; only the
choice of the fault vector still uses `service_segment`.

## Writes in one clock: `same-clock-writes.patch`

`spk286_operand.sv`: `done` also in the clock in which the BIU takes a posted write, instead of a clock later
through `checked_q`. The parameter `SAME_CLOCK_WRITES` turns it off.

## Shorter checks for a write: `write-checks.patch`

- `posted_write_checked` (`spk286.sv`): range and segment type per segment in parallel, one late choice. It may say no
  to a good write, never yes to a bad one: `spk286_operand.sv` uses it only for `done`, and the write itself
  still goes through all the checks.
- `waited_done`: `done` without that term, for reads, descriptors, gates and other accesses that are never posted.
- The stack range is compared for each possible offset before the choice between them.

## Address chosen early: `address-select.patch`

`stack_select`, `string_select` and `stack_push` come from `operation` alone, without `allowed` or the
valid bits. They count only together with `operand_request`, which has all of those. `segmented_offset`, for
`segment_address`, leaves out ports and vectors: `operand_physical_address` gives them their own.

## End of a string instruction: `string-end.patch`

`string_once` (`spk286.sv`): without a repeat prefix, `BRANCH_REPEAT_CONTINUE` retires the instruction and
allows the overlapped start, as `jump_not_taken` does. Off with `OVERLAPPED_START` at 0.

## Shorter test for the overlapped start: `early-done.patch`

`early_done` (`spk286_micro_executor.sv`): the terms of `operation_done` that belong to the operations marked
EARLY, and to `jump_not_taken` and `string_once`. Every term is in `operation_done` too, so one that is missing can only
make the next instruction start a clock later. An operation added to `EARLY_OPERATIONS` needs its term here.

## Two quotient bits per clock: `fast-divide.patch`

`spk286_muldiv.sv`: the compare-and-subtract step twice in a row, for the ordinary divider and for the byte form with its
captured overflow behaviour. 5 clocks for a byte division and 9 for a word one, with the one for signs.

## Shorter test for events at a start: `start-events.patch`

`start_blocked` (`spk286_events.sv`) takes the place of `event_request` in `idle_start`, `chain_start` and
`prefix_accept`. All of them require `!event_active`. It takes `start_fault` (`spk286.sv`) instead of `fault_request`, and
leaves out software interrupts and the boundaries of a repeat. What is left out needs an active micro-operation that
cannot end an instruction, or a memory access that is not done. Here a missing term would be an error, not a lost
clock: an operation added to `EARLY_OPERATIONS` must not be able to fault in the clock in which it is done. Under
Verilator a start with `event_request` stops the simulation ("start over an event").

## One-bit shifts and constants: `one-bit-shifts.patch`

A shift by one becomes `DECODE_UNARY_RM`, `READ_RM`, `ALU_RM` in the microcode compiler, and the result and flags of
the one-bit shift go in place of the ALU's (`shift_one` in `spk286_alu_decode.sv` gives the flags that change).
`DECODE_GROUP3` does `not` and `neg` of a register in the decode. With `DECODE_MODRM_DIRECT` (`direct_ends` in
`spk286_operand_decode.sv`) the decode of a register form is done with its ModR/M byte. It is only for sequences whose
next operation changes nothing: an invalid ModR/M is seen a clock later.

## Operands read during the decode: `early-operands.patch`

`DECODE_DISPATCH` (it was `DECODE_GROUP3`) is the decode and the dispatch of a group. `DECODE_MODRM_EARLY` ends with
the last byte of the ModR/M and its displacement (`bytes_end`); the address is worked out in the next clock
(`resolving_q`), so the next operation must not use it. `DECODE_MODRM_SEG` and `DECODE_EXCHANGE8/16` end with the ModR/M
byte of a register form, and an exchange reads REG there. `READ_EXCHANGE` reads both registers of opcodes 90h-97h,
`STORE_SEG_RM16` stores a segment register without a temporary.
`WRITE_SEG16_TMP0` can now be the last operation of an instruction. A load that fails its checks must therefore not
report that it is done: the instruction would retire in the clock of its fault, and an interrupt that waits would
take the place of the fault.

## Fewer steps in string instructions: `string-steps.patch`

`WRITE_STRING_REPEAT` is `WRITE_STRING_TMP0` and `BRANCH_REPEAT_CONTINUE`: the test is made in the clock in which the
store is done. If the store counts CX in that same clock, the count is still to come (`count_spent`).
`STEP_STRING_STORE` reads the accumulator and steps DI. Without a repeat prefix `start_entry` (`spk286.sv`) begins
behind `BRANCH_REPEAT_EMPTY`; the compiler checks that it is the first operation.

## What a register write writes is chosen early: `write-choice.patch`

`string_index_select`, `descriptor_result_select` and `segment_pop_sp_select` choose the register and the value; the
signals of the same names with `_write` or `_commit` have the completion in them and only enable the write. Between
the two no other register write can be asked for: these operations have the memory to themselves. Under Verilator the
old choice is worked out as well and `$fatal` stops the run if a write differs.

## Fewer steps for far pointers and segment loads: `far-pointers.patch`

`CHECK_RM32` sets `pair_q`; the first read of an operand after it moves the address on to the second word, so
`SET_EA_PLUS2` is not used any more. `WRITE_SEG16_TMP0` is an EARLY operation; `early_done` has it only in real mode and
not for SS (a protected-mode load can fault, and SS must give its shadow to a whole instruction). FF /6 has the routine
`PUSH_RM16`.

## The unit tests

`unit-tests.patch` is for SPK286's own unit tests (not used by `make`). Many of them demand that
a write has ended when the instruction ends; with it they wait for the write first. The stages
that hold the response of a write are left out: there is none. The tests that go
through the steps of an instruction have the new number of steps, without the `END` that is gone.
