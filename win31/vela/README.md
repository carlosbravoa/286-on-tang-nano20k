# Vela: a taskbar, a Start menu, a desktop and file windows for Windows 3.1

For Windows 3.1 in standard mode on a 286. It can take the place of Program Manager, or run beside it. It replaces no file of Windows:
to be the shell is one line of `SYSTEM.INI`, and so are the new buttons. The groups stay in Program Manager's own files, which both can use.

**State:** the first steps of a shell in the manner of Windows 95. Runs in an emulator, in a retail Windows 3.1 and in an early
version (3.1.026), with the board's driver for 256 colours and with the VGA driver. Not tried on the board yet.

- **Start menu** (the button, or Ctrl+Esc): the groups of Program Manager with their icons, files, settings, Run, Shut Down.
  Menus follow the mouse and submenus open by themselves; arrows, Enter, Esc and first letters work too.
  The right button (or Shift+F10) on *Programs*, a group or a program changes them: new group, new shortcut, rename, remove, properties, put on the desktop.
- **Instead of Program Manager:** *Start Windows with Vela*, in the menu of the right button on the clock or in *Vela Settings*. From the next start on, Windows starts with Vela, which
  runs what `load=`, `run=` and the StartUp group say (not the group if Shift is held down), knows the shortcut keys of the programs, and
  answers installers that want to add a group or icons. The same choice again brings Program Manager back.
- **Documents**, in the Start menu: a link to one folder, `C:\DOCUMENT` (`Documents=` under `[Vela]` in `VELA.INI`), made when it is opened for the first time.
  The right button puts it on the desktop.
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
- **Find** (Start menu, or F3 on the desktop and in a file window, which gives it the folder on view): looks for files and folders by name, by the text in them, or both.
  `read` finds every name with "read" in it; `*.txt` and `read*, *.bmp` work too. Capitals do not matter, and letters like é or ñ are found in files of Windows and of DOS.
  Results can be used while it still searches: open them, or show them in their folder; a click on the title of a column sorts. It stops at 2000. Hidden files are left out unless file windows show them.
- **Recycle Bin:** what is deleted from a hard disk goes there and can be put back where it was. What is deleted from a floppy disk is gone;
  it asks first. File Manager and DOS do not know the bin: what they delete is gone too.
- **Taskbar:** a button for each window, and the clock. A click shows a window or minimises it, the right button has its menu.
  Maximised windows end above the taskbar; minimised ones are only in it. A program that takes the whole screen hides it.
- **Shut Down:** exit Windows, restart it, or restart the computer. After a restart of Windows, Vela is there only if it is the shell or `WIN.INI` starts it.
- **Right button on the clock** or on an empty place: cascade, tile, minimise all, *Vela Settings*, start Windows with Vela, exit Vela (not when it is the shell).
- **Vela Settings** (*Settings* in the Start menu, the right button on the clock, or *Desktop Background* on the desktop), a window with three pages:
  - *Background*: wallpaper and pattern, with a picture of how the screen will look.
  - *Colors*: the schemes of Control Panel, one in the manner of Windows 95 ("Vela"), that of Windows, or each colour by itself; a click on the
    picture chooses the part. All this is kept where Control Panel keeps it (`WIN.INI`, `CONTROL.INI`), so both show the same.
  - *General*: English or Spanish, the clock, start Windows with Vela, the folder for documents, and new buttons and icons.
- **New buttons and icons**, if the display driver is the one of `../svga-driver`: other minimise, maximise and
  restore buttons, arrows, check boxes and icons of messages. Windows loads them when it starts, so the change shows then, and it stays
  when Vela is not running. The line `look=vela` in `[286svga]` of `SYSTEM.INI` is all it writes.

## Using it

`make vela WATCOM=...` builds it, `make card` puts it on the card as `C:\VELA`. To install it, run `INSTALL.EXE` in Windows (*File*, *Run* in Program Manager).
It asks for the language, the folder, and whether Vela takes the place of Program Manager, runs beside it or is started by hand.
If `286SVGA.DRV` is with it, or in the folder `SVGA` beside its own, it can set up the display driver of the board too; that driver works on no other computer.

- **A newer version:** run its `INSTALL.EXE`. Files in use are replaced while Windows restarts; an early 3.1 cannot do that, and there the installer
  says what to type in DOS (`C:\WINDOWS\VELAUPD.BAT`).
- **To remove it:** `INSTALL.EXE`, *Remove*. Program Manager comes back, and so does the display driver from before if the installer had changed it.
  Documents, the Recycle Bin and `VELA.INI` stay.

Without installing: `win c:\vela\vela.exe`.

To go back by hand, from DOS: in `C:\WINDOWS\SYSTEM.INI`, under `[boot]`, write `shell=progman.exe`. If Vela is the shell and cannot start, it says so and
starts Program Manager.

## How it works

- `velahook.c` is a DLL that Windows calls inside every program (hooks of windows made, destroyed, activated, minimised, maximised). It only leaves
  a message for the taskbar, except that a window being maximised is told that the screen is shorter (`WM_GETMINMAXINFO`).
  The hook that sees all messages is there only for that moment: it would make everything slower.
- `vela.c`: the taskbar. It asks Windows for its windows whenever something happens, and once a second. A minimised window is
  moved to just below the screen.
- `desktop.c`: one window below all the others; Windows itself paints the wallpaper in it (`WM_ICONERASEBKGND`, as behind a minimised window).
  The icons are lines of `VELA.INI`. Neither this window nor the taskbar is ever the active one: a window that is not seen owns the taskbar and has the
  keyboard for both, and Alt+Tab passes them by.
- `shell.c`: what Windows and other programs expect of a shell: the startup, and a hidden window of the class `Progman` that answers DDE
  (`PROGMAN` for installers, `Shell`/`AppProperties` for DOS windows, which ask for their icon, name and directory). If Program Manager is there, Vela leaves
  the answers to it, and tells it to read the groups again when they have changed.
- With no other window on the screen a DOS window would never start: it goes round the windows with `GetNextQueueWindow` until it is back at itself, and Windows answers 0.
  Then, and only then, Vela's own hidden window can be seen; it has no size, and Alt+Tab shows it as "Vela" (`keep_one` in `vela.c`).
- `menu.c`: the menus, windows of their own. `groups.c` reads the `.GRP` files, `grpedit.c` changes them: the new file is written whole beside the old one before it takes its place. `icons.c` makes the icons of 16 x 16 points from those of 32 x 32,
  all in one bitmap, because the memory of GDI for objects is 64 KB for all programs.
- `files/`: `VELAFILE.EXE`, the file windows. `files.c` is the window, `list.c` and `tree.c` its two sides, `drag.c` dragging, `ops.c` copying, moving and
  deleting, `bin.c` the Recycle Bin, `props.c` the properties, `dos.c` the calls to DOS. Windows that show the same folder tell each other of changes.
  Drops from and to other programs are those of File Manager (`WM_DROPFILES`).
- `settings/`: `VELASET.EXE`, the settings; it tells the taskbar when `VELA.INI` has changed. `boot.c` is the line `shell=` and the line `look=`.
- `find/`: `VELAFIND.EXE`. It searches in small steps between messages, so other programs go on. It shares `files/dos.c` with the file windows. The editable
  combo box of an early 3.1 loses the first letter typed into it, so there Find puts the letters in by itself.
- `install/`: `INSTALL.EXE`. Windows reads parts of a running program again from its file, so a file in use is never written over: the new one waits as `.NW_`.
- The Recycle Bin is a hidden directory `\VELABIN` on each hard disk. Its file `INDEX` says where each thing was; the bin goes away when it is empty.
- `common.c` is what both programs share. `icon.py` and `files/pics.py` draw the pictures.

Early versions of 3.1 lack `SetWindowsHookEx`, `GetWindowPlacement` and others, and their `ShellExecute` starts programs minimised;
Vela does without. They cannot restart Windows or the computer either: those choices of Shut Down are grey there. In those versions a document (not a program) given to Run may still open minimised.

## Tests

- `test/imports.py SYSTEM_DIRECTORY VELA.EXE VELAFILE.EXE VELASET.EXE VELAFIND.EXE INSTALL.EXE VELAHOOK.DLL`: whether that Windows has every function that they call.
- `test/run.py DISK OUTDIR`: Windows in QEMU (`../vm`); it presses keys, moves the mouse and leaves pictures to look at.
  The tests `f_...` are those of the file windows: they put files in `C:\TEST`, and afterwards look on the disk itself whether each file is where it should be,
  with the same bytes, and whether the disk is sound (`fsck.fat`). The tests `set_...` are those of the settings. `find_...` are those of Find. `i_...` are those of the installer; they need `VELA=` and `SVGA=`, the directories where Vela and the driver were built. The tests `s_...` are those of the shell; they read the group files from the disk.
  `s_dde` needs `DDETEST=` the path of `test/ddetest.c`, built with Open Watcom: it talks to Vela as an installer does.
  `s_setup` needs the `SETUP.EXE` of Windows on the disk, and `s_dos` a DOS prompt that works.
  `VMS=` is how many machines run at once (8); with more than the computer can take, tests fail that are right.

The Spanish test disk crashes ("Invalid Opcode") when a DOS prompt is opened, with Vela and without it.
Its FreeDOS is not complete: it needs `SHARE.COM`. This is not a fault of Vela.

A DOS window that was left and is opened again stays black in QEMU with the driver for 256 colours, with Program Manager too; it works, but is not seen.
