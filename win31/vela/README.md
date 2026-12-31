# Vela: a taskbar, a Start menu, a desktop and file windows for Windows 3.1

For Windows 3.1 in standard mode on a 286. It runs beside Program Manager and changes no file of Windows, but for one line of `SYSTEM.INI` if the new buttons are turned on.

**State:** the first steps of a shell in the manner of Windows 95. Runs in an emulator, in a retail Windows 3.1 and in an early
version (3.1.026), with the board's driver for 256 colours and with the VGA driver. Not tried on the board yet.

- **Start menu** (the button, or Ctrl+Esc): the groups of Program Manager with their icons, files, settings, Run, Shut Down.
  Menus follow the mouse and submenus open by themselves; arrows, Enter, Esc and first letters work too.
- **Desktop:** icons for programs and documents. Double click or Enter opens them; drag them to another place, several at once with a frame
  around them or Ctrl. The right button has a menu: arrange, new shortcut, background; and on an icon: open, remove, properties
  (name, program, directory, icon). To put something there: the right button on a program of the Start menu, or drag files from
  a file window or File Manager. Files dropped on the icon of a program are opened with it, on a folder they are moved there, on the Recycle Bin they are
  deleted. Arrows, first letters, F2, Del
  and Shift+F10 work too; Alt+F4 with no window shuts down. Wallpapers and patterns of Windows stay as they are.
- **File windows** (*Files* in the Start menu, *Computer* or a folder on the desktop): the drives and folders as a tree on the left, the files on the
  right as large icons, a list or with size, type and date. Copy, cut, paste, rename, new folder, properties; drag files to a folder, the tree, another
  window, the desktop or a program: they are moved on the same drive and copied to another, always copied with Ctrl, and Esc stops it.
  The tree can be switched off in *View*. Each window is a program of its own, so a long copy holds up nothing else.
- **Recycle Bin:** what is deleted from a hard disk goes there and can be put back where it was. What is deleted from a floppy disk is gone;
  it asks first. File Manager and DOS do not know the bin: what they delete is gone too.
- **Taskbar:** a button for each window, and the clock. A click shows a window or minimises it, the right button has its menu.
  Maximised windows end above the taskbar; minimised ones are only in it. A program that takes the whole screen hides it.
- **Shut Down:** exit Windows, restart it, or restart the computer. After a restart of Windows, Vela is there only if `WIN.INI` starts it.
- **Right button on the clock** or on an empty place: cascade, tile, minimise all, English or Spanish, exit Vela.
- **New Buttons and Icons**, in the same menu, if the display driver is the one of `../svga-driver`: other minimise, maximise and
  restore buttons, arrows, check boxes and icons of messages. Windows loads them when it starts, so the change shows then, and it stays
  when Vela is not running. The line `look=vela` in `[286svga]` of `SYSTEM.INI` is all it writes.

## Using it

`make vela WATCOM=...` builds it, `make card` puts it on the card as `C:\VELA`. Then `win c:\vela\vela.exe`, or for every start
`run=c:\vela\vela.exe` under `[windows]` in `WIN.INI`.

## How it works

- `velahook.c` is a DLL that Windows calls inside every program (hooks of windows made, destroyed, activated, minimised, maximised). It only leaves
  a message for the taskbar, except that a window being maximised is told that the screen is shorter (`WM_GETMINMAXINFO`).
  The hook that sees all messages is there only for that moment: it would make everything slower.
- `vela.c`: the taskbar. It asks Windows for its windows whenever something happens, and once a second. A minimised window is
  moved to just below the screen.
- `desktop.c`: one window below all the others; Windows itself paints the wallpaper in it (`WM_ICONERASEBKGND`, as behind a minimised window).
  The icons are lines of `VELA.INI`. Neither this window nor the taskbar is ever the active one: a window that is not seen owns the taskbar and has the
  keyboard for both, and Alt+Tab passes them by.
- `menu.c`: the menus, windows of their own. `groups.c` reads the `.GRP` files. `icons.c` makes the icons of 16 x 16 points from those of 32 x 32,
  all in one bitmap, because the memory of GDI for objects is 64 KB for all programs.
- `files/`: `VELAFILE.EXE`, the file windows. `files.c` is the window, `list.c` and `tree.c` its two sides, `drag.c` dragging, `ops.c` copying, moving and
  deleting, `bin.c` the Recycle Bin, `props.c` the properties, `dos.c` the calls to DOS. Windows that show the same folder tell each other of changes.
  Drops from and to other programs are those of File Manager (`WM_DROPFILES`).
- The Recycle Bin is a hidden directory `\VELABIN` on each hard disk. Its file `INDEX` says where each thing was; the bin goes away when it is empty.
- `common.c` is what both programs share. `icon.py` and `files/pics.py` draw the pictures.
- *Desktop Background* asks `MAIN.CPL` for its page; early versions do not have that file, and Control Panel opens instead.

Early versions of 3.1 lack `SetWindowsHookEx`, `GetWindowPlacement` and others, and their `ShellExecute` starts programs minimised;
Vela does without. They cannot restart Windows or the computer either: those choices of Shut Down are grey there. In those versions a document (not a program) given to Run may still open minimised.

## Tests

- `test/imports.py SYSTEM_DIRECTORY VELA.EXE VELAFILE.EXE VELAHOOK.DLL`: whether that Windows has every function that they call.
- `test/run.py DISK OUTDIR`: Windows in QEMU (`../vm`); it presses keys, moves the mouse and leaves pictures to look at.
  The tests `f_...` are those of the file windows: they put files in `C:\TEST`, and afterwards look on the disk itself whether each file is where it should be,
  with the same bytes, and whether the disk is sound (`fsck.fat`).

The Spanish test disk crashes ("Invalid Opcode") when a DOS prompt is opened, with Vela and without it.
Its FreeDOS is not complete: it needs `SHARE.COM`. This is not a fault of Vela.
