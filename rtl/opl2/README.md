# OPL2 (YM3812)

The AdLib's sound chip: [opl2_fpga](https://github.com/gtaylormb/opl2_fpga) by Greg Taylor (commit e1abf4b), LGPL-3.0-or-later
(`COPYING.LESSER`), with the fixes that [opl3-tang20k](https://github.com/carlosbravoa/opl3-tang20k) found by comparing
its parent, opl3_fpga, with Nuked-OPL3 and a real YMF262. `rtl/adlib.sv` puts it on the bus, with the timers and the reset.

Changed here (each file says so in its header):

- vibrato depth, tremolo period, and the tremolo bit of the right operator (from opl3-tang20k)
- the level: it was 6 dB too loud
- rhythm mode: opl2_fpga had lost the bit that turns it on, so the drums were silent
- waveform select enable (bit 5 of register 01h), which an OPL2 has and an OPL3 does not
- annotations for Gowin; no FIFO, DAC or LEDs: it all runs on the CPU clock

It replaced JTOPL, which played strong feedback very differently from the chip, had key scale levels 1 and 2 exchanged,
turned the first channels down by 2 or 3 dB, and lost operator registers written less than 20 microseconds apart.
CANYON.MID's opening 12 seconds with the Windows FM instruments, average spectrum against Nuked-OPL3 (third-octave bands):
JTOPL 6.5 dB off (12.4 at worst), this one 0.1 dB (0.2).

`tests/opl2_test.cpp` compares it with Nuked-OPL3 sample by sample: 98 to 100 % of the samples are identical.
Two things are not: feedback 7 (chaotic: the smallest difference grows) and the noise of the snare, hi-hat and cymbal
(another random sequence); there the level agrees within 0.1 dB.
