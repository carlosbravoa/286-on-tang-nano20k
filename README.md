# 286 on the Tang Nano 20K

A complete 286 PC in one small FPGA: a Sipeed Tang Nano 20K (GW2AR-18, 20,736 logic cells). CPU, chipset, cache,
VGA with SVGA, AdLib, Sound Blaster, HDMI, mouse and disk all fit in it, in 89 % of the cells, and nothing else
does the work: there is no second processor.

**And it is fast. In TOPBENCH it beats every real 286 we compared it with, an overclocked 27 MHz one included, while
running at 25.3 MHz.**

| Machine | [TOPBENCH](https://github.com/MobyGamer/TOPBENCH) score |
|---|---|
| IBM AT, 6 MHz | 11 |
| IBM AT, 8 MHz | 13 |
| Compaq Deskpro 286, 12 MHz | 22 |
| 286 clone, 16 MHz | 42 |
| *This machine, v0.3.1* | *43* |
| M216, 20 MHz | 50 |
| Overclocked 286, 27.2 MHz | 64 |
| **This machine, v1.0.0** | **96** |

That is 2.2 times the previous release at the same clock: the speed comes from the design (shorter instructions, a
cache that reads ahead, writes that nobody waits for), not from more MHz. The real machines' scores are from TOPBENCH's
own database; all the numbers and how they were taken are in [docs/benchmarks.md](docs/benchmarks.md), and every step,
with where it leaves the specification, in [docs/optimizations.md](docs/optimizations.md).

**Too fast for your game?** Some old programs expect an old machine.
[v0.3.1](https://github.com/carlosbravoa/286-on-tang-nano20k/releases/tag/v0.3.1) runs about as fast as a 286 at
16 MHz; it lacks what came later (mode X, SVGA, expanded memory).

It is not a copy of the PC/AT: the CPU is a real 80286 design (SPK286), the rest is a small chipset of our own with the
ports PC software expects. The goal is DOS and games. On the board it boots FreeDOS from an SD card and has run Monkey
Island, Lotus, SkyRoads, Commander Keen 4, Civilization and Windows 3.1 in standard mode ([which games run](docs/games.md)).
Another computer can type, read the screen and copy files to and from its disk over the USB cable. It is a hobby
project tested on one board: expect to find something that does not work.

![Windows 3.1 on the board: Paintbrush, Calculator and Clock](docs/windows31-board.jpg)

## What you need

| Item | Notes |
|---|---|
| Sipeed Tang Nano 20K | the FPGA board (GW2AR-18). HDMI, the SD card slot, 8 MB of SDRAM and the USB port are all on it |
| USB keyboard adapter | a CH9350 USB host module, or a Raspberry Pi Pico acting as one: the board has no USB port for a keyboard |
| USB keyboard, and a mouse if wanted | plugged into the adapter |
| Micro SD card | any size; the machine uses up to 2 GB of it |
| HDMI monitor and cable | 640x480 at 60 Hz, with sound |
| USB-C cable | power, flashing, and the PC link to another computer |
| Three jumper wires | adapter to the board's header |

![The two boards and their three wires](docs/wiring.jpg)

The Tang Nano 20K (top) and a CH9350 module (bottom). Three wires join them:

| Adapter | Tang Nano 20K header |
|---|---|
| 5V | 5V |
| GND | GND (any) |
| TX (TXD) | pin 53 |

The pin numbers are printed on the underside of the board. Nothing else is connected: no
resistors, and the adapter's RX stays free. The adapter sends the keyboard's and the mouse's
USB reports as CH9350 frames (115200 baud, 8N1), which the FPGA turns into PC scancodes and
mouse movement.

- **CH9350 module:** set its switches to host mode, state 0 (data sent as it comes), 115200
  baud. Keyboard and mouse go into its two USB sockets.
- **Raspberry Pi Pico:** it must be programmed to be a USB host (TinyUSB) and to send each
  report as a CH9350 frame on its UART TX at 115200 baud; the frames are described at the top
  of `rtl/kbd_ch9350.sv`. The keyboard goes on the Pico's USB socket with an OTG adapter.

On the board, button S1 is the reset button. Flash the bitstream from the
[releases](https://github.com/carlosbravoa/286-on-tang-nano20k/releases) with
`openFPGALoader -b tangnano20k -f pc286-vX.Y.Z.fs`, write the card image to the SD card (see
below), and the machine boots FreeDOS.

## The machine

| Part | How |
|---|---|
| CPU | [SPK286](https://github.com/aitorgomez-net/SPK286), in `ref/SPK286`, made about twice as fast at the same clock by 31 steps in the CPU and the memory around it (`rtl/cpu_fast`, [docs/optimizations.md](docs/optimizations.md); `PLAINCPU=1` builds it without). The hardware task switch is left out of the build and replaced by a stand-in that faults (`rtl/cpu_trim`); `NOLOADALL=1` leaves LOADALL out as well (about 3,900 logic cells less in all), `FULLCPU=1` builds the whole CPU |
| RAM | the board's 8 MB SDRAM: 640 KB, plain RAM at C0000-FBFFF, 6.7 MB above 1 MB; a 32 KB cache in block RAM in front of it (`rtl/sdram_bridge.sv`) |
| BIOS | our own (`bios/`), 16 KB in block RAM at FC000 |
| Video | text 40x25 and 80x25, CGA 320x200x4 and 640x200x2, VGA 320x200x256 (mode 13h) with the VGA palette, the same in four planes ("mode X": 320 by 200, 240, 400 or 480 in 256 colours, with page flipping, split screen and latch copies), EGA/VGA 16 colours in four planes (modes 0Dh, 0Eh, 10h, 12h: write modes 0-3, data rotate, set/reset, bit mask, functions, both read modes, start address, line length, pixel panning, split screen, palette registers; `rtl/ega_planes.sv`), SVGA 640x480 in 256 colours (VESA mode 101h); 640x480 at 60 Hz on HDMI, or 640x400 at 70 Hz as a VGA card sends it (`make bitstream LINES=449`) (`rtl/video.sv`) |
| Keyboard | CH9350 (or a Pico acting as one) on pin 53, as on the Atari816; turned into set 1 scancodes at ports 60h/64h |
| Mouse | the same CH9350; the driver (INT 33h) is in the BIOS, and so is the interface of a PS/2 mouse (INT 15h AH=C2h), which Windows uses |
| Disk | SD card on an SPI port (E0h/E1h); the BIOS reads and writes sectors itself. Drive B: is served by another computer over the PC link |
| AdLib | OPL2 at 388h/389h (Greg Taylor's [opl2_fpga](https://github.com/gtaylormb/opl2_fpga) with fixes, [`rtl/opl2`](rtl/opl2/README.md); nearly every sample the same as Nuked-OPL3's), mixed with the speaker into the HDMI sound |
| Sound Blaster | version 2.0 at 220h, IRQ 7, DMA 1: 8-bit sound, direct or through DMA (`rtl/sblaster.sv`, with the one DMA channel it needs); no recording, MIDI or compressed sound |
| Timer, interrupts, speaker | 8254 (channels 0 and 2), two 8259s, port 61h; the speaker is heard over HDMI |
| PC link | a monitor on the USB serial port types keys, moves the mouse, reads and writes RAM, resets the machine and copies files to and from its disk (`rtl/monitor.sv`, `tools/pc286ctl.py`; see below and [docs/pc-link.md](docs/pc-link.md)) |
| Memory window | D0000-DFFFF can show any four 16 KB pages of the 8 MB (ports ECh-EEh): the BIOS copies to and from extended memory with it (INT 15h AH=87h), expanded memory (`EMS.SYS`) uses it |

Everything the machine needs is logic or x86 code in the BIOS.

A program can come back from protected mode by a CPU reset, as on the AT: CMOS byte 0Fh
(ports 70h/71h, without the clock) with methods 05h, 09h and 0Ah (`tests/pmtest.asm`).
Windows 3.1 runs in standard mode, on the board too (`docs/windows31-sim.png` is the
simulator's picture): on FreeDOS with Microsoft's HIMEM.SYS, which needs the CPU's LOADALL;
VGA 640x480 in 16 colours, the PS/2 mouse driver. Windows refuses other XMS drivers.
Type `SHARE` before `WIN`: without it the MS-DOS prompt inside Windows ends with "Invalid Opcode", as it does with FreeDOS on other
machines ([issue 58](https://gitlab.com/FreeDOS/issue-reporting/-/issues/58)). `SHARE.COM` is on the card image from
v1.1.0 on; with it in `ref/dos/bin`, `make card` loads it at the start of a card that has Windows.
The clock is the BIOS' (INT 1Ah): the time of day is its tick count, the date is kept beside it;
both live through a reset, not through power off. The boot screen says whether they are set,
and T in its three seconds of countdown asks for them; the PC link sets them too. Expanded memory
(LIM EMS 3.2) is a driver, `EMS.SYS`: take the REM away before its line in `FDCONFIG.SYS`; the number is how many KB.
BIOS text in the 16-colour modes has the VGA's size: 80x30 in 640x480, 80x25 in 640x350.
The BIOS copies the 8x16 font to C000:0 at power on, and an 8x14 one behind it (7.5 KB of the RAM there).
The planes take the top 256 KB of the SDRAM, and the VESA mode 64 KB more (6.7 MB of extended memory are left).

SVGA: VESA mode 101h, 640x480 in 256 colours (INT 10h, AH = 4Fh, version 1.2). One window of 64 KB at A0000h, banks 0-4,
with the function to change them that VESA programs call directly. The picture can start at any of the first 32 lines.
The BIOS writes no text in it. Only with the 525-line raster, as mode 12h (`tests/svgatest.asm`; `tests/svgacard.asm` is a test card to look at).

A Windows 3.1 display driver for it is in [win31/svga-driver/](win31/svga-driver/README.md): 640x480 in 256 colours, standard mode, for the 286.
It runs on the board.
[win31/iris/](win31/iris/README.md) is a picture viewer for Windows 3.1 on the 286: JPEG, PNG, GIF and BMP.
[win31/lyra/](win31/lyra/README.md) is a music player for it: MOD, S3M and WAV, and MIDI and the music of games on the AdLib.
[win31/pictor/](win31/pictor/README.md) is a paint program for it: layers, soft brushes, selections, undo; PNG and OpenRaster.
[win31/folio/](win31/folio/README.md) is a word processor for it: RTF, Word documents, Markdown and PDF, with the lines where they will be on paper.
[win31/cards/](win31/cards/README.md) has FreeCell and Spider for it, with the cards of Windows' own Solitaire.
For whoever writes another one: `docs/svga-driver-spec.md`.

Which games run and which do not: `docs/games.md`. Tyrian 2000, a 386 game, runs with the patch in [games/tyrian286/](games/tyrian286/README.md). What is known to go wrong: `docs/open-problems.md`.

## SD card

    make card                                           # build/card.img, 128 MB
    make card CARD_MB=2016                              # up to 2 GB
    sudo dd if=build/card.img of=/dev/sdX bs=1M conv=fsync   # the whole card is overwritten

The image is drive C: with FreeDOS, the XMS driver (FDXMS286: DOS loads high, 618 KB free)
and everything in `dos-disk/` (not in git; one directory per program). It boots from C:.
It sets `BLASTER` and runs `MOUSE.COM` (`dos/mouse.asm`): the mouse driver is in the BIOS, but DOS
takes its interrupt vectors at start, and this has the BIOS put them back (INT 15h, AX=C2FFh).

Layout: sector 0 is the partition table (one FAT16 partition from sector 4032, up to 2 GB);
sector 64 can hold a floppy image, which is then drive A: and is booted first. C: is an
ordinary partition: it can be mounted on a PC to copy files. Files can also be sent to a card
that is in the machine: `tools/pc286ctl.py put FILE C:/DIR` (see the PC link below).

    tools/mkhd.py build/hd.img --size-mb 64 --from FLOPPY.img --root dos-disk --xms FDXMS286.SYS
    tools/mkcard.py build/card.img --hd build/hd.img [--floppy FLOPPY.img]
    tools/fatimg.py build/card.img@4032 put FILE        # add a file to C: (@64: to A:)

Needs in `ref/dos/` (not in git): the FreeDOS 1.3 boot floppy and the FDXMS286 package. More FreeDOS programs, if you want them
on the card, go into `ref/dos/bin`: the release has CHOICE, COMP, EDIT, FIND, LABEL, MODE, MOVE, SHARE, SORT and TREE from
the [FreeDOS 1.3 packages](https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3/base/).

Windows: install it once (on a PC emulator, onto `build/hd.img`), copy its directory to
`dos-disk/WINDOWS`, and `make card` does the rest: with `WINDOWS/HIMEM.SYS` there, the card
loads that driver and not FDXMS286, and `C:\WINDOWS` is on the path. Then `win`.

## PC link: remote control and file transfer

The board's USB cable carries a serial port (115200 8N1). It sends the BIOS' text and takes
commands for a small monitor in the FPGA, which `tools/pc286ctl.py` on the other computer
talks to. The monitor is hardware beside the CPU, so keys, mouse, screen and memory work
whatever the machine runs. The full guide is [docs/pc-link.md](docs/pc-link.md).

    tools/pc286ctl.py ping                            # is the machine there?
    tools/pc286ctl.py type 'dir\r'                    # keys
    tools/pc286ctl.py key ctrl-alt-del
    tools/pc286ctl.py screen                          # the text screen
    tools/pc286ctl.py wait 'C:\>' 60                  # until that text is on the screen
    tools/pc286ctl.py shot picture.png                # a graphics screen
    tools/pc286ctl.py mouse 20 -5                     # and click
    tools/pc286ctl.py peek 40:17 2                    # RAM; also poke, save and load a file
    tools/pc286ctl.py clock                           # set the date and time to this computer's
    tools/pc286ctl.py reset

Files, with the machine at the DOS prompt:

    tools/pc286ctl.py put game.zip mygame/ C:/GAMES   # files and whole directories
    tools/pc286ctl.py get 'C:/GAMES/SAVE*.DAT' saves/
    tools/pc286ctl.py serve disk.img                  # be drive B: with a FAT image

They go through a drive B: that has no hardware: the BIOS leaves each request in its data
area, and the tool reads and writes the machine's memory through the monitor. About 8 to
11 KB a second to the machine and 5 KB a second back; names must be 8.3.

The port is `--port`, else `$PC286_PORT`, else `/dev/ttyUSB1`. Only RAM is read: not the ROM,
not the video registers (a picture has the BIOS' colours and starts at the start of video
memory). The same tool talks to the simulator: `build/simsys --pty build/pty ...`, then
`--port build/pty --timeout 300`.

## Directories

- `rtl/` the machine; `rtl/board/` what is specific to the Tang Nano 20K (clocks, SDRAM, HDMI:
  the blocks proven by the Atari816 project)
- `bios/` the BIOS (NASM)
- `sim/` the simulator (Verilator): RAM, an SD card, a CH9350 keyboard and the serial port as models
- `tools/` card and hard disk images, a FAT tool, the remote control, the keyboard table, the palette
- `tests/` small boot sectors that test one thing each (video modes, mouse, memory move,
  protected mode, sound, the clock, the PC link and its drive B:), and `tests/run.py`, which runs them all
  in the simulator
- `tests/opl2_test.cpp` compares the AdLib with Nuked-OPL3 sample by sample (how to build it is in the file)
- `tests/cputest.asm` a DOS program that checks the CPU on the machine itself (how to build it is in the file)
- `tests/cputrace/compare.py` runs random programs on the CPU as built and on SPK286 as it comes, and compares the bus cycles
- `docs/` the PC link guide, [benchmarks](docs/benchmarks.md) against real 286 machines, the [optimisations](docs/optimizations.md) and where they leave the specification, pictures
- `board/` pins, timing constraints, the Gowin build script
- `fit/` the first measurements (SPK286 alone on this FPGA)
- `ref/` reference repositories and DOS images (not in git; see below)

## Building

Needs: Verilator 5, NASM, Python 3, the Gowin IDE (for the bitstream; the Education edition is enough and needs no
licence, tried with V1.9.11.03). `make bitstream` looks for Gowin in `~/Documents/gowin`; if yours is somewhere else, set
`GOWIN_HOME` to the directory that has `IDE/` in it.

    git clone https://github.com/aitorgomez-net/SPK286 ref/SPK286
    make sim                 # the BIOS and the fast simulator (build/sim)
    make build/simsys        # the whole system with video (build/simsys), slower
    make bitstream           # Gowin: build/gowin/pc286/impl/pnr/pc286.fs
    make bitstream GOWIN_HOME=/opt/gowin   # the same, with Gowin in another place
    make bitstream LINES=449 # the same with the 640x400 at 70 Hz raster

    build/sim --sd build/card.img --screen --expect 'A:\>' --type 'dir\r'
    build/simsys --sd build/card.img --cycles 9000000 --ppm frame.ppm
    tests/run.py             # all the tests: about 10 minutes

## Licences

The project is free software under the GNU General Public License, version 3 or (at your
option) any later version; the text is in `LICENSE`. Parts by others keep their own licences, all
compatible with it: `rtl/board/sdram_nestang.v` is Apache-2.0
(nand2mario), `rtl/board/hdmi/` is MIT (hdl-util/hdmi), `rtl/opl2/` is LGPL-3.0-or-later (Greg Taylor), `rtl/board/gw2ar_sdram.sv` is GPL-3.0-or-later (or CC-BY-NC-SA-4.0),
SPK286 (not in this repository: clone it into `ref/SPK286`) is MIT, the fonts come from the
SeaBIOS VGA BIOS (see `fonts/README.md`).

## Acknowledgements

This machine stands on the work of others. The hard parts were theirs; thank you.

- **Aitor Gómez García**, for [SPK286](https://github.com/aitorgomez-net/SPK286): a complete
  80286 with its own microcode, checked against captures from real chips. It is the heart of
  this machine, used with changes for speed, and the reason it can run protected mode and Windows.
- **Greg Taylor**, for [opl3_fpga and opl2_fpga](https://github.com/gtaylormb/opl2_fpga): the OPL2 behind the
  AdLib and Sound Blaster music; and **Nuke.YKT**, for [Nuked-OPL3](https://github.com/nukeykt/Nuked-OPL3), which it is checked against.
- **Jose Tejada** (jotego), for [JTOPL](https://github.com/jotego/jtopl), the OPL2 of this machine up to version 1.1.
- **nand2mario**, for the SDRAM controller of [NESTang](https://github.com/nand2mario/nestang),
  which makes the Tang Nano 20K's memory fast enough to sit behind a CPU.
- **Sameer Puri** and the [hdl-util/hdmi](https://github.com/hdl-util/hdmi) contributors, for
  the HDMI output with sound.
- **The FreeDOS project**, Jim Hall and all its contributors, for a free DOS that boots on a
  286, and **Till Gerken** and **Martin Strömberg** for FDXMS286, the XMS driver on the card.
- **The SeaBIOS, Bochs and LGPL VGA BIOS authors**, for the fonts.
- **Sipeed**, for the Tang Nano 20K, and the **openFPGALoader**, **Verilator** and **NASM**
  projects, for the tools everything here is built and tested with.
- [The **Atari816** project](https://github.com/carlosbravoa/atari816) on this same board, where the clocks, SDRAM, HDMI and keyboard
  adapter were first made to work.
