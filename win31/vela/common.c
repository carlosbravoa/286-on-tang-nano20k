/* common.c - what the taskbar and the file windows share: texts, fonts, boxes
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "common.h"

HINSTANCE inst; HFONT plain, bold; int lang;

char *text(int id) { static char b[3][200]; static int k; k = (k + 1) % 3; b[k][0] = 0; LoadString(inst, lang + id, b[k], sizeof b[0]); return b[k]; }
void copy(char FAR *to, char FAR *from, int most) { while (--most > 0 && *from) *to++ = *from++; *to = 0; }

void paint_line(HDC dc, int x, int y, int w, int h, int gray) { SelectObject(dc, GetStockObject(gray)); PatBlt(dc, x, y, w, h, PATCOPY); }
void draw_box(HDC dc, int x, int y, int w, int h, int down)
{
    paint_line(dc, x, y, w, 1, down ? BLACK_BRUSH : WHITE_BRUSH); paint_line(dc, x, y, 1, h, down ? BLACK_BRUSH : WHITE_BRUSH);
    paint_line(dc, x, y + h - 1, w, 1, down ? WHITE_BRUSH : BLACK_BRUSH); paint_line(dc, x + w - 1, y, 1, h, down ? WHITE_BRUSH : BLACK_BRUSH);
    if (down) { paint_line(dc, x + 1, y + 1, w - 2, 1, GRAY_BRUSH); paint_line(dc, x + 1, y + 1, 1, h - 2, GRAY_BRUSH); }
    else { paint_line(dc, x + 1, y + h - 2, w - 2, 1, GRAY_BRUSH); paint_line(dc, x + w - 2, y + 1, 1, h - 2, GRAY_BRUSH); }
}
void draw_text(HDC dc, char FAR *s, int x, int y, int w)
{
    int n = lstrlen(s), dots;
    if (LOWORD(GetTextExtent(dc, s, n)) <= w) { TextOut(dc, x, y, s, n); return; }
    dots = LOWORD(GetTextExtent(dc, "...", 3));
    while (n && (int)LOWORD(GetTextExtent(dc, s, n)) + dots > w) n--;
    TextOut(dc, x, y, s, n); TextOut(dc, x + LOWORD(GetTextExtent(dc, s, n)), y, "...", 3);
}

char *first_word(char FAR *s) { static char w[128]; int i; copy(w, s, sizeof w); for (i = 0; w[i] && w[i] != ' '; i++) ; w[i] = 0; return w; }

int is_program(char *p)                  /* and not a document */
{
    char *e = 0; static char *ends[] = { ".EXE", ".COM", ".BAT", ".PIF" }; int i;
    for (; *p; p++) if (*p == '.') e = p; else if (*p == '\\' || *p == ':') e = 0;
    if (!e) return 1;
    for (i = 0; i < 4; i++) if (!lstrcmpi(e, ends[i])) return 1;
    return 0;
}

void fonts_open(void)
{
    plain = CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
    bold = CreateFont(-11, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
}
