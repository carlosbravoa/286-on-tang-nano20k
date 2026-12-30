/* lay.h - lines and pages.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Where a line ends depends on the font as it is in its file, not on the screen: so it ends there on paper and in a PDF too. */
typedef struct { u16 ok, asc, desc, gap; u16 FAR *wid; } Face;         /* in parts of 2048 of its size; wid: of the 256 characters */
Face *face_of(Look l);
void faces_forget(void);
u32  font_table(u8 font, u8 style, const char *tag, u32 at, void FAR *to, u16 n);       /* of the window or the tests: a part of the TrueType file; how much there was */
void font_plain(u8 font, u8 style, Face *f);    /* and if it is not one: from the screen */
extern const u16 high[32];                      /* 128 to 159 in Unicode */
u8   small_size(Look l);                        /* in halves of a point, smaller if it is raised or lowered */

typedef struct { u16 w, h, left, right, top, bottom; char head[82], foot[82]; } Page;    /* margins; what goes above and below, with &p and so on as in Notepad */
extern Page page;
#define TEXT_W() (page.w - page.left - page.right)
#define TEXT_H() (page.h - page.top - page.bottom)
#define DEFTAB 720

#pragma pack(1)
typedef struct { u16 from, to, asc, h; u32 wide; u8 last; u32 id; } Line;     /* id: another one if it looks different; h: how high, asc: down to where the letters stand; wide: in WIDE(); last: not justified */
#pragma pack()
#define MAXLINES 3000
#define MAXLINE 400                             /* characters in a line */
extern Line FAR *lines;                         /* of the paragraph that was laid last */
u16  lay(Rec FAR *r);                           /* how many */
u32  para_height(Rec FAR *r, u16 n);            /* with what is above and below, as laid */
void line_x(Rec FAR *r, Line FAR *l, u8 first, i16 *x);          /* where each of its characters begins, and the last one ends, from the left margin */
u8   lay_begin(void);
u16  number_next(Seq *s, const Props *p, u16 at); u16 number_of(u16 p);                          /* of a numbered paragraph */

/* ---- pages ---- */
typedef struct { u16 p, line; } Start;
#define MAXPAGES 4000
extern Start FAR *pages; extern u16 npages; extern u8 paged;     /* so many so far; paged: all of them are known */
Line FAR *lines_of(u16 p, u16 *n);              /* until the next call */
u8   lay_sync(void);                            /* to be called after a change, before anything of this; 0: there was none */
void page_again(u16 from, u16 n, u16 was);      /* n paragraphs are there in place of others */
void page_all_again(void);                      /* after heights were forgotten */
u8   page_some(u16 paras);                      /* goes on; 0: all done */
u16  page_of(u16 p, u16 line);

/* ---- a page as it goes to paper, to its preview or to a PDF ---- */
typedef void (*Out)(const u8 FAR *s, u16 n, Look l, const i16 *x, i16 y);      /* characters that look the same, where each begins and the last ends, from the edge of the paper; y: where they stand */
void page_out(u16 n, Out out);                  /* pages from 0; all have to be known */
u8   marker(u16 p, char *s);                    /* what a paragraph of a list begins with; how many characters */
i16  marker_at(const Props FAR *p); Look marker_look(Rec FAR *r);
#define RAISE(l) (FLAGS(l) & SUPER ? SIZE(l) * 10 / 3 : FLAGS(l) & SUB ? -(SIZE(l) * 5 / 4) : 0)
void stamp(char what, char *s);                 /* of the window or the tests: f the file, d the date, t the time; 40 characters at most */
