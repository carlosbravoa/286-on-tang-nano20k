# FreeCell and Spider on a 286

Two card games for Windows 3.1 in standard mode on an 80286, with the cards of Windows' own Solitaire.

- FreeCell: the usual numbered games, 1 to 1000000 (1 to 32000 are those of Microsoft's); as many cards in one go as the free cells and columns allow.
- Spider with one, two or four suits; the twelve backs of Solitaire.
- Drag the cards, or click on them and on the place, or click twice. Undo as far back as the beginning, hints, statistics.
- The game that you leave half way is there when you come back.

**The pictures of the cards are Microsoft's and are not here.** The games read them, when they start, from the `SOL.EXE` of the Windows that they run in, in its
directory or in that of the game. In a window 640 points wide the ten columns of Spider do not fit side by side with cards of 71 points; there each
one covers 8 points of the margin of the one on its left. The cards are never made narrower: leaving out some of their columns spoilt the faces and the symbols.

**State:** both run in Windows 3.1 in an emulator, English and Spanish, in 256 and in 16 colours. Spider has been played on the board, before
its cards were shown whole; the rest has not been tried there yet.

| Key | | Key | |
|---|---|---|---|
| F1 | how to play | F2, F3, F4 | a new game, one by its number, this one again |
| Ctrl+Z or Backspace | undo | H | a hint; again, another |
| D | Spider: ten more cards | Esc | choose nothing |
| Double click | FreeCell: home, or else to a cell; Spider: to the best place | Right button | see a covered card |

They speak English; *Help, En español* changes them to Spanish, and `FREECELL.INI` and `SPIDER.INI` remember it, with the statistics. The game
in progress is in `FREECELL.SAV` and `SPIDER.SAV`, beside the programs.

## How it works

`state.c` has the cards and undoing, `freecell.c` and `spider.c` the rules, where the piles are and the hints; `table.c` is the window, the same for both;
`pics.c` takes the pictures from `SOL.EXE`. The table is drawn in memory and copied to the window. Cards that move are laid over a copy of the part of
the table where they were and will be, so nothing flickers. The saved game is its number and the moves; they are played again, by the rules, to open it.

## Building

As Iris: `make cards WATCOM=/directory/of/open-watcom` makes `build/cards/FREECELL.EXE` and `SPIDER.EXE`, and `make card` puts them on the card in
`C:\CARDS`. `icon.py` draws the icons.

## Tests

`test/all.sh`: the rules on this computer, with the checks of memory of gcc on, against others written apart in Python: known games, every move that is allowed, hints, undoing.
