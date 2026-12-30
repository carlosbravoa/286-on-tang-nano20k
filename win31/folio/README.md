# Folio: writing on a 286

A word processor for Windows 3.1 in standard mode on an 80286 without a coprocessor.

- Letters: any font of Windows, sizes, bold, italic, underlined, struck out, raised, lowered, 16 colours and more from files.
- Paragraphs: styles (three headings and a title), left, centred, right, justified, indents, space before and after, lines apart, tabs of three kinds,
  lists with bullets and numbers in four levels.
- Pages: paper, margins, a line above and below with the number of the page, page breaks, headings that stay with what follows.
- Undo and redo, find and replace, count of words, a ruler to drag, zoom, preview, printing.
- Opens and saves **RTF** and **Word documents** (the `.docx` of today), **Markdown**, text. Opens **Windows Write** files. Saves **PDF**.
- Every half a minute it keeps a copy, and offers it if the power went.

The lines break in the same places on the screen, on paper and in the PDF: they are measured with the widths in the TrueType files, not with those of
the screen.

**State:** runs in Windows 3.1 in an emulator, English and Spanish, in 256 and in 16 colours, also without TrueType fonts. Printing was tried with the
PostScript driver. Not tried on the board yet, nor dropping files on the window. Pictures and tables in a file are not shown: a table becomes lines with
tabs, a picture is left out, and Folio says so before it writes over such a file.

DOS has names of 8 letters and 3, so a Word document is called `.DOC` here. What is in it is a `.docx`: on a modern computer rename it to `.docx`.
The real `.doc` of old versions of Word is not read.

**Markdown** (`.MD`) is shown as a document, not as its signs: headings, lists, quotes, code, tables, links, bold and the rest. What Folio has no place
for (pictures, HTML, notes) stays in grey as it is written, and goes back to the file as it was. The address of a link is in grey after it, to be read and
changed there. Folio asks before it saves in Markdown what Markdown has not, such as other fonts or centred paragraphs. What changes in a file that is
saved again: each paragraph is one line, the marks are always the same ones (`-`, `*`, three signs around code), and `[text][name]` gets its address.
Letters that Windows 3.1 does not have become `?`, and Folio says so before it writes over the file. In a table, a line that is too long goes on at the
left edge, not in its column.

| Key | | Key | |
|---|---|---|---|
| Ctrl+B, I, U | bold, italic, underlined | Ctrl+L, E, R, J | left, centred, right, justified |
| Ctrl+Alt+0 to 3 | normal, headings | Ctrl+1, 5, 2 | lines apart: 1, 1.5, 2 |
| Ctrl+Shift+L | bullets | Ctrl+M, Ctrl+Shift+M | more and less indent |
| Ctrl+Enter | new page | Shift+Enter | new line, same paragraph |
| Ctrl+F, Ctrl+H, F3 | find, replace, again | Ctrl+Z, Ctrl+Y | undo, redo |
| F2 | preview; click: near or far | F12 | save as |

`* ` or `1. ` at the beginning of a paragraph starts a list; `# `, `## ` and `### ` make a heading. A click on the ruler puts a tab (with Shift a right one, with Ctrl a centred one); drag it off
to take it away. A document can be given as a parameter. `FOLIO /C LIST` converts files without asking: each line of LIST has a file and the name of the new
one. It speaks English; *Help, En español* changes it to Spanish, and `FOLIO.INI` remembers it.

## How it works

- **The document** (`text.c`) is a record for each paragraph: its letters, the runs that look the same, its properties. A step keeps the records that it
  changed as they were. A key changes one record, whatever the size of the document.
- **The layout** (`lay.c`) keeps the lines of the paragraphs in the window. After a change only that paragraph is broken into lines again; the pages after
  it are counted when nothing is typed, and only up to where they fall as before.
- **The window** (`view.c`) compares the lines it should show with those it shows, moves what is the same and draws the rest.
- **Files**: `io.c` has the ZIP, deflate and XML, `docx.c`, `rtf.c` (also Write and text), `md.c` and `pdf.c` the formats. The
  Markdown writer reads each line back in memory, and if the signs would mean something else it tries others. What is saved goes to another file first, and
  takes the name of the old one when it is whole. In a PDF, Arial, Times New Roman and Courier New are the fonts that every reader has; others go into it.
- The hot loops are 286 assembly (`hot.asm`).

Times in an emulator slowed to 4 million instructions a second, an estimate of the board, with a document of 3 pages and one of 109:

| | 3 pages | 109 pages |
|---|---|---|
| a letter typed | 42 ms | 42 ms |
| a page down | 0.2 s | 0.5 s |
| opening RTF | 4.3 s, most of it starting | 12 s |
| saving RTF, Word, PDF | 0.2, 0.7, 1.2 s | 4.6, 15, 34 s |

The README of this project (17 KB of Markdown, 6 pages) opens in 6.4 s the first time, most of it Windows preparing the fonts (5.8 s for the same text in
RTF), and in 2.2 s after that; it is saved in 1.2 s.

## Building

As Iris: `make folio WATCOM=/directory/of/open-watcom` makes `build/folio/FOLIO.EXE`, and `make card` puts it on the card as `C:\FOLIO\FOLIO.EXE`.
`icon.py` draws the icon and the buttons.

## Tests

`test/all.sh DIR FONTS` builds the engine for this computer in DIR and runs, also with the checks of memory of gcc: `edit.py` and `low.py` (steps, undo and find against a
model), `lay.py` (lines against another way to break them), `keep.py` (what is kept against working it out anew), `files.py` (documents through every format;
damaged files), `office.py` (what LibreOffice reads and writes), `md.py` (Markdown against markdown-it, if Python has it: what is read, and what the
file that is saved means; given files, it tries those). FONTS has the fonts of a Windows as `Arial-0.ttf` to `Arial-3.ttf` (1 bold, 2 italic).
Apart: `write.py` compares Write files with LibreOffice, `pdfpos.py` the place of every letter in the PDFs of two versions. `FOLIO /C` in Windows and `host.c`
here must write the same files, byte by byte.
