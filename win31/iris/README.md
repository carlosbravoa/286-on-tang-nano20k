# Iris: pictures on a 286

A picture viewer for Windows 3.1 in standard mode on an 80286 without a coprocessor. It opens JPEG (also progressive),
PNG, GIF and BMP, and the arrows go through the pictures of the directory.

**State:** runs in Windows 3.1 in an emulator, with the board's driver for 256 colours and with the VGA driver.
Not tried on the board yet, nor dropping a file on the window anywhere.

| Key | |
|---|---|
| Right, Down, Page Down, Space | next picture (after the last one, the first) |
| Left, Up, Page Up, Backspace | previous picture |
| Home, End | first, last |
| Enter, F11, F, double click | full screen, and back; Esc leaves it |
| 0, 1, `*` | fit to the window, actual size, one or the other |
| Ctrl with the arrows, or drag | move a picture that is larger than the window |
| Ctrl+O | open |

A file can also be dropped on the window or given as a parameter. *File, Open pictures from File Manager with Iris* makes
File Manager open JPG, PNG and GIF files with it. It speaks English; *Help, En español* changes it to Spanish and is
remembered (in `IRIS.INI`, in the directory of Windows).

## How it works

- **Colours.** Each picture gets a palette of its own, 236 colours (Windows keeps the other 20), and the error of each
  point is spread over its neighbours. A picture with few colours is shown exactly. On a screen of 16 colours those are used.
- **Large photos** are not decoded whole: blocks of 8 x 8 points are made as 4 x 4, 2 x 2 or 1 point when that is enough
  for the window (`jpeg.c`), and the rows are made smaller as they come (`scale.c`).
- **While you look** at one picture the next one is made, and then the previous one, so that an arrow usually shows it at once.
  An arrow while a picture is being read gives up that work. A white line at the bottom shows how far it has got.
- **Actual size** keeps as much as fits in memory: with 5.7 MB free, about 1.3 million points.
- What is transparent in a PNG is shown over white. Of a GIF, only the first image. JPEG photos are turned as the camera says.
- The hot loops are 286 assembly (`hot.asm`); next to each call, under `#ifdef HOST`, is the same thing in C.

## Building

With [Open Watcom 2](https://github.com/open-watcom/open-watcom-v2/releases) (its Linux file is a zip: unpack it, and
`chmod +x binl64/*`):

    make iris WATCOM=/directory/of/open-watcom

makes `build/iris/IRIS.EXE`; `make card` puts it on the card as `C:\IRIS\IRIS.EXE`.

## Tests

- `test/all.sh`: the readers on this computer. 535 files of every kind compared with Pillow, and 12000 damaged ones with
  the checks of memory of gcc on.
- `test/test16.py IRIS.EXE IRIS.map HOST FILE...`: the 286 code of the program itself, in an emulated 286 in protected mode
  (from the tests of the driver), gives the same points and colours as the build for this computer. HOST is made by
  `all.sh DIR`, the files too; the map is in `build/iris-obj`. With `-p` it shows where the time goes: an estimate from
  the board's clocks for each instruction, 5 s for a photo of 800 x 600 and 40 KB made to fit 320 x 240, 8 s for one of 200 KB.
- `../vm`: Windows itself, in QEMU.
