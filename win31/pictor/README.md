# Pictor: painting on a 286

A paint program for Windows 3.1 in standard mode on an 80286 without a coprocessor.

- Layers, up to 12, each with its strength and its way of mixing (normal, multiply, screen). Pictures up to 2000 x 2000 points.
- Soft brushes at parts of a point, smooth strokes, pencil, airbrush, eraser, mirror; fill, gradients, lines, rectangles, ellipses, text with soft edges.
- Selections: rectangle, ellipse, by hand, by colour; adding and taking away. Move, cut, copy, paste, also with other programs.
- Undo and redo, as many steps as there is memory for.
- Size, turning, flipping; brightness, contrast, hue, strength, greys, sepia, blur, sharpen.
- Opens ORA (OpenRaster), PNG, JPEG, GIF, BMP. Saves ORA, which keeps the layers and which GIMP and Krita open too, PNG and BMP.

It works in 24 bits and with 256 steps of transparency; the screen shows it with 216 colours and a pattern. The file has the full colours.

**State:** runs in Windows 3.1 in an emulator, English and Spanish, in 256 and in 16 colours. Not tried on the board yet, nor dropping files
on the window. Pictures larger than 2000 points are read smaller.

| Key | | Key | |
|---|---|---|---|
| B, P, A, E | brush, pencil, airbrush, eraser | M, C, S, W | select a rectangle, an ellipse, by hand, by colour |
| F, G, L, R, O, T | fill, gradient, line, rectangle, ellipse, text | V, H, Z, I | move, hand, zoom, take a colour |
| Page Up, Down or ], [ | size of the brush | 1 to 9, 0 | strength |
| X, D | swap the two colours; black and white | +, -, *, / | larger, smaller, 100%, the whole picture |
| Space and drag | move the view | Tab | hide the panels |
| Shift | a straight line from the last stroke; a square, a circle; add to the selection | Ctrl | take away from the selection |
| Right button | take a colour | Esc | stop what is being done |

Double click on the first colour to choose any, on a layer to name it. A picture can be given as a parameter. It speaks English; *Help, En español*
changes it to Spanish, and `PICTOR.INI` remembers it.

## How it works

- **The picture** is in tiles of 64 x 64 points, 4 bytes each, the colours already multiplied by how much they cover (`doc.c`). Where nothing has been
  painted there is no tile. A step keeps the tiles that it changed as they were: undoing exchanges them. When memory is short the oldest steps go first.
- **A stroke** (`brush.c`) collects in a mask the most that each point has been covered, and paints with it over what was there before the stroke: so it
  does not get darker where it crosses itself. The tip is prepared for places at quarters of a point.
- **The window** (`view.c`, `pictor.c`) is made in strips when Windows asks for them; if a key or a button comes, the rest waits.
- Multiplying is reading a table of 64 KB (`mul`). The hot loops are 286 assembly (`hot.asm`); `hotc.c` is the same in C.
- **Files**: the readers are those of [Iris](../iris/README.md), with transparency; `load.c` adds OpenRaster, `save.c` has a deflate of its own. What is
  saved goes to another file first, and takes the name of the old one when it is whole.

Estimates for the board, for 128 x 128 points: showing them 0.11 s with one layer, a fill 0.22 s, a gradient 0.22 s, saving a PNG
that does not compress well 1 s.

## Building

As Iris: `make pictor WATCOM=/directory/of/open-watcom` makes `build/pictor/PICTOR.EXE`, and `make card` puts it on the card as
`C:\PICTOR\PICTOR.EXE`. `icon.py` draws the icon and the buttons.

## Tests

- `test/all.sh`: the parts that paint, on this computer. Strokes, fills, layers, undo, selections, sizes and what the window shows, against models in numpy; files
  against Pillow and zipfile; damaged files and too little memory, with the checks of memory of gcc on.
- `test/build16.sh DIR` and `test/test16.py DIR/T16.EXE DIR/T16.map LIB [SEED [COUNT]]`: the 286 code, in an emulated 286 in protected mode, paints
  random pictures point by point as the build for this computer (LIB is the `pic.so` of `all.sh DIR`). `-l`: each routine of `hot.asm` alone; `-p`: the times above.
