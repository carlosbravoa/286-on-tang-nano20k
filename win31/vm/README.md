# Windows 3.1 on this computer, as on the board

For tests of Windows programs and of the display driver, in QEMU. Windows and FreeDOS are your own; nothing of them is here.

- `emuboard.asm` makes QEMU's VGA look like the board's SVGA to the display driver: its memory at 700000h, the picture
  at 7B0000h, the name of the board in the BIOS. `nasm -f bin emuboard.asm -o EMUBOARD.COM`, and start it before Windows.
  Without it the driver refuses to load.
- `vm.py` starts a disk image, presses keys and takes pictures of the screen. `icount='shift=7,sleep=on'` makes it about
  as slow as the board, to see what happens while a program works.

A disk: `tools/mkhd.py disk.img --size-mb 60 --from FREEDOS_FLOPPY.img --root DIRECTORY`, with the directory of Windows
and `EMUBOARD.COM` in DIRECTORY, a `FDAUTO.BAT` that runs `emuboard`, and `DEVICE=C:\WINDOWS\HIMEM.SYS` in `FDCONFIG.SYS`.
Greys look coarser than they are: QEMU shows level 1 of 63 as 7 of 255, and level 2 as 8.
