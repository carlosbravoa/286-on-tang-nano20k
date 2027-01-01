# 286 on the Tang Nano 20K.
#   make sim            build the simulator (build/sim) and the BIOS
#   make boot           boot the test card image in the simulator
#   make card           the SD card image, with what is in dos-disk/
#   make bitstream      Gowin build for the Tang Nano 20K (never flashes); LINES=449: 640x400 at 70 Hz
#                       GOWIN_HOME: where Gowin is installed (the directory that has IDE/ in it)
S := ref/SPK286
# The CPU without the hardware task switch (rtl/cpu_trim has a stand-in that faults).
# NOLOADALL=1 leaves LOADALL out as well (Microsoft's HIMEM.SYS needs it); FULLCPU=1 builds
# the whole SPK286.
ifndef FULLCPU
CPU_OUT := $(addprefix $(S)/rtl/spk286_,task_switch_service.sv tss_service.sv tss_descriptor_service.sv task_segment_service.sv)
CPU_IN  := rtl/cpu_trim/spk286_task_switch_service.sv
ifdef NOLOADALL
CPU_OUT += $(S)/rtl/spk286_loadall_service.sv
CPU_IN  += rtl/cpu_trim/spk286_loadall_service.sv
endif
endif
# A faster CPU: a copy of SPK286 with the patches of rtl/cpu_fast, its microcode made again.
# PLAINCPU=1 builds SPK286 as it is, with two outputs more that the memory wants (plain.patch).
# After changing between the two: make clean-cpu
ifndef PLAINCPU
C       := build/cpu_fast
PATCHES := $(addprefix rtl/cpu_fast/,posted-writes.patch fast-muldiv.patch fast-strings.patch overlap.patch limit-checks.patch fast-reads.patch fused.patch rare-checks.patch overlapped-start.patch stack-select.patch byte-pairs.patch direct-fetch.patch jump-not-taken.patch rare-checks-2.patch same-clock-writes.patch write-checks.patch address-select.patch string-end.patch early-done.patch fast-divide.patch start-events.patch one-bit-shifts.patch early-operands.patch string-steps.patch write-choice.patch far-pointers.patch)
else
C       := build/cpu_plain
PATCHES := rtl/cpu_fast/plain.patch
endif
MICRO := $(addprefix $(C)/microcode/generated/spk286_microcode_,pkg.sv rom.sv sync_rom.sv)
CPU := $(MICRO) $(C)/rtl/spk286_protected_pkg.sv $(C)/rtl/spk286_tss_pkg.sv \
       $(patsubst $(S)/%,$(C)/%,$(filter-out %_pkg.sv $(CPU_OUT),$(wildcard $(S)/rtl/*.sv))) $(CPU_IN)
SYS := rtl/video.sv rtl/sdram_bridge.sv rtl/uart_tx_fifo.sv rtl/monitor.sv rtl/pc286_system.sv
RTL := rtl/pic8259.sv rtl/pit8254.sv rtl/kbd8042.sv rtl/kbd_ch9350.sv rtl/spi_port.sv rtl/opl2/opl2_pkg.sv $(filter-out %_pkg.sv,$(wildcard rtl/opl2/*.sv)) rtl/adlib.sv rtl/sblaster.sv rtl/ega_planes.sv rtl/pc286_core.sv
BIOS_SRC := $(wildcard bios/*.asm)

sim: build/sim build/bios16.hex build/hid_table.hex

build/bios.bin: $(BIOS_SRC)
	@mkdir -p build
	nasm $(NASMFLAGS) -f bin bios/bios.asm -o $@ -l build/bios.lst

build/bios16.hex: build/bios.bin
	od -An -v -tx2 -w2 $< > $@

build/hid_table.hex: tools/mkhidtable.py
	@mkdir -p build
	python3 $< $@

# a patch that does not fit stops the build
$(filter $(C)/%,$(CPU)): $(C)/made ;
$(C)/made: $(PATCHES) $(wildcard $(S)/rtl/*.sv $(S)/microcode/source/*.mc) $(S)/tools/microcode/compile_microcode.py
	rm -rf $(C) && mkdir -p $(C)
	cp -r $(S)/rtl $(S)/microcode $(S)/tools $(C)
	cat $(PATCHES) | patch -p1 -F0 -d $(C)
	cd $(C) && python3 -m tools.microcode.compile_microcode
	touch $@ && sleep 0.1 && touch $(filter $(C)/%,$(CPU))

clean-cpu:
	rm -rf build/cpu_fast build/cpu_plain build/sim build/simsys build/obj build/obj_sys

build/sim: $(RTL) $(CPU) sim/sim_main.cpp build/bios16.hex build/hid_table.hex
	verilator --cc --exe --build -j 8 -O3 --x-assign fast --no-timing --x-initial fast -Wno-fatal -Wno-WIDTH -Wno-UNUSED \
	    -Wno-PINMISSING -Wno-UNOPTFLAT -Wno-CASEINCOMPLETE -Wno-DECLFILENAME -Wno-UNDRIVEN -Wno-SYNCASYNCNET \
	    -I$(S)/rtl --top-module pc286_core -Mdir build/obj -o ../sim \
	    $(CPU) $(RTL) sim/sim_main.cpp -CFLAGS "-O3 -march=native" > build/verilator.log 2>&1 || (tail -40 build/verilator.log; false)

VFLAGS := --cc --exe --build -j 8 -O3 --x-assign fast --x-initial fast --no-timing -Wno-fatal -Wno-WIDTH -Wno-UNUSED \
	    -Wno-PINMISSING -Wno-UNOPTFLAT -Wno-CASEINCOMPLETE -Wno-DECLFILENAME -Wno-UNDRIVEN -Wno-SYNCASYNCNET -Wno-MULTIDRIVEN -I$(S)/rtl

# the whole system (bridge to the SDRAM, video): slower, makes pictures
build/simsys: $(RTL) $(SYS) $(CPU) sim/sim_main.cpp build/bios16.hex build/hid_table.hex
	verilator $(VFLAGS) --top-module pc286_system -Mdir build/obj_sys -o ../simsys \
	    $(CPU) $(RTL) $(SYS) sim/sim_main.cpp -CFLAGS "-O3 -march=native -DSYSTEM" > build/verilator_sys.log 2>&1 || (tail -40 build/verilator_sys.log; false)

GOWIN_HOME ?= $(HOME)/Documents/gowin
# Gowin's own libraries, for gw_sh only: they break other programs
GW_SH = LD_LIBRARY_PATH="$(GOWIN_HOME)/IDE/lib" QT_PLUGIN_PATH="$(GOWIN_HOME)/IDE/plugins/qt" QT_QPA_PLATFORM=minimal "$(GOWIN_HOME)/IDE/bin/gw_sh"

bitstream: build/bios16.hex build/hid_table.hex $(filter $(C)/%,$(CPU))
	@test -x "$(GOWIN_HOME)/IDE/bin/gw_sh" || { echo "No Gowin in $(GOWIN_HOME): make bitstream GOWIN_HOME=/path/to/gowin"; false; }
	FULLCPU=$(FULLCPU) PLAINCPU=$(PLAINCPU) NOLOADALL=$(NOLOADALL) LINES=$(LINES) $(GW_SH) board/build.tcl > build/gowin.log 2>&1 || (grep ERROR build/gowin.log || tail -5 build/gowin.log; false)
	@grep -A4 "Resource Usage Summary" -m1 build/gowin/pc286/impl/pnr/pc286.rpt.txt | tail -3

# The SD card image: C: with FreeDOS, the XMS driver and everything in dos-disk/ (not in git:
# put your programs there, a directory each). It boots from C:.
#   sudo dd if=build/card.img of=/dev/sdX bs=1M conv=fsync
FDBOOT := ref/dos/144m/x86BOOT.img
XMS := ref/dos/xms/fdxms286/BIN/FDXMS286.SYS
# more of FreeDOS than its boot floppy has (SHARE.COM, EDIT.EXE...): what is in this directory goes to C:\FREEDOS\BIN
DOSBIN := ref/dos/bin
card:
	@mkdir -p dos-disk
	nasm -f bin dos/mouse.asm -o build/MOUSE.COM
	nasm -f bin dos/ems.asm -o build/EMS.SYS
	python3 tools/mkhd.py build/hd.img --size-mb $(or $(CARD_MB),128) --from $(FDBOOT) --xms $(XMS) $(if $(wildcard $(DOSBIN)),--bin $(DOSBIN)) --root dos-disk $(if $(wildcard build/svga/286SVGA.DRV),--dir build/svga=SVGA) $(if $(wildcard build/iris/IRIS.EXE),--dir build/iris=IRIS) $(if $(wildcard build/lyra/LYRA.EXE),--dir build/lyra=LYRA) $(if $(wildcard build/pictor/PICTOR.EXE),--dir build/pictor=PICTOR) $(if $(wildcard build/folio/FOLIO.EXE),--dir build/folio=FOLIO) $(if $(wildcard build/cards/*.EXE),--dir build/cards=CARDS)
	python3 tools/mkcard.py build/card.img --hd build/hd.img

# The Windows 3.1 driver for 640x480 in 256 colours, from the source of Windows 3.1 (not here; see win31/svga-driver/README.md):
#   make windrv WIN31=directory with drivers/ and core/
# make card puts the result on the card as C:\SVGA; there, C:\SVGA\SVGA turns it on and C:\SVGA\VGA off.
windrv:
	@test -n "$(WIN31)" || (echo 'make windrv WIN31=directory of the Windows 3.1 source'; false)
	@mkdir -p build/svga
	python3 win31/svga-driver/build.py $(WIN31) build/win31/new
	cp build/win31/new/OBJ/DISPLAY.DRV build/svga/286SVGA.DRV
	nasm -f bin win31/svga-driver/setdrv.asm -o build/svga/SETDRV.COM
	sed 's/$$/\r/' win31/svga-driver/SVGA.BAT > build/svga/SVGA.BAT
	sed 's/$$/\r/' win31/svga-driver/VGA.BAT > build/svga/VGA.BAT

# Iris, the picture viewer for Windows 3.1 (win31/iris), with Open Watcom 2.  make card puts it on the card as C:\IRIS
iris:
	@test -n "$(WATCOM)" || (echo 'make iris WATCOM=directory of Open Watcom 2'; false)
	WATCOM=$(abspath $(WATCOM)) win31/iris/build.sh build/iris

# Pictor, the paint program for Windows 3.1 (win31/pictor), the same way: C:\PICTOR
pictor:
	@test -n "$(WATCOM)" || (echo 'make pictor WATCOM=directory of Open Watcom 2'; false)
	WATCOM=$(abspath $(WATCOM)) win31/pictor/build.sh build/pictor

# Folio, the word processor for Windows 3.1 (win31/folio), the same way: C:\FOLIO
folio:
	@test -n "$(WATCOM)" || (echo 'make folio WATCOM=directory of Open Watcom 2'; false)
	WATCOM=$(abspath $(WATCOM)) win31/folio/build.sh build/folio

# FreeCell and Spider for Windows 3.1 (win31/cards), the same way: C:\CARDS
cards:
	@test -n "$(WATCOM)" || (echo 'make cards WATCOM=directory of Open Watcom 2'; false)
	WATCOM=$(abspath $(WATCOM)) win31/cards/build.sh build/cards

# Lyra, the music player for Windows 3.1 (win31/lyra), the same way: C:\LYRA
lyra:
	@test -n "$(WATCOM)" || (echo 'make lyra WATCOM=directory of Open Watcom 2'; false)
	WATCOM=$(abspath $(WATCOM)) win31/lyra/build.sh build/lyra

boot: sim build/card.img
	build/sim --sd build/card.img --screen $(ARGS)

clean:
	rm -rf build
.PHONY: sim boot clean bitstream card windrv iris lyra pictor folio cards
