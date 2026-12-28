# Posted writes

`posted-writes.patch` changes three files of SPK286 (made on commit f1e4089, MIT): the CPU goes
on a clock after the bus unit has taken a memory write, as a real 286 does, and does not wait
for the write to end. `make` applies it to copies of the files in `build/cpu_fast`;
`ref/SPK286` is not changed. `PLAINCPU=1` builds without it.

- `spk286_operand.sv`: a posted write completes a clock after it is accepted. Limits and access
  rights are checked before that, as always, so no fault comes late.
- `spk286_biu.sv`: a posted write gives no response. The next access waits until the bus unit is
  free: the accesses and their order are the same as before.
- `spk286.sv`: the parameter `POSTED_WRITES`, and which writes are posted: not I/O, not while the
  bus is locked, and not those of descriptors, TSS, LOADALL and protected mode interrupts.

`unit-tests.patch` is for SPK286's own unit tests (not used by `make`). Many of them demand that
a write has ended when the instruction ends; with it they wait for the write first. The stages
that hold the response of a write are left out: there is none.
