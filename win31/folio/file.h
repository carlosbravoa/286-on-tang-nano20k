/* file.h - reading and writing files.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <setjmp.h>
enum { E_OK, E_OPEN, E_FORMAT, E_DATA, E_MEMORY, E_STOP };
#ifdef HOST
#define NEVER __attribute__((noreturn))
#else
#define NEVER
#endif
extern jmp_buf bail; void fail(int e) NEVER;
/* of the window, or of the tests: one file to read, one to write */
u16  file_read(void FAR *to, u16 n); void file_seek(u32 to); extern u32 file_size;
u8   file_write(const void FAR *p, u16 n); void file_back(u32 to);      /* file_back: the place where it goes on writing */
u8   working(u16 done, u16 all);                /* shown while it goes on; not 0: stop */

/* ---- io.c: bytes in, from the file or from a member of a ZIP file; bytes out, as they are or packed ---- */
extern u8 *in_p, *in_e;
int  in_more(void);                             /* the next one, or -1 at the end */
#define GETC() (in_p < in_e ? (int)*in_p++ : in_more())
void in_file(void);                             /* the whole file, from its beginning */
u8   zip_open(void);                            /* 0: it is not one */
u8   zip_member(const char *name);              /* what follows is read from it; 0: there is none */
void out_file(void);
void put(const void FAR *p, u16 n); void puts_(const char *s); void putn(i32 v); void putch_(u8 c); void out_flush(void); u32 out_at(void); void out_patch(u32 at, u32 v);        /* ten digits there */
void pack_begin(u8 zlib); void pack_end(void);  /* what is put between them goes out packed */
void zip_begin(void); void zip_add(const char *name); void zip_end(void);

/* ---- XML ---- */
enum { X_END, X_OPEN, X_CLOSE, X_TEXT };        /* an empty element is opened and closed */
extern char x_name[40]; extern u8 x_text[256]; extern u16 x_n;
u8   x_begin(void); u8 x_next(void); char *x_attr(const char *name);    /* NULL: it has none */
void x_skip(void);                              /* the rest of the element that was opened */
void x_put(const u8 FAR *s, u16 n);             /* text, in UTF-8 and with its entities */
void utf_put(u8 c);                             /* a character, in UTF-8 */
u8   txt_begin(void); int txt_get(void);        /* text, whatever its letters are kept in: Windows, UTF-8, two bytes each (1) */
u8   ansi_of(u32 u);                            /* a character of Unicode as Windows has it, or something like it; 0: nothing */

/* ---- the formats ---- */
extern u8 lost;                                 /* what the file has and Folio does not keep */
enum { L_TABLE = 1, L_PICTURE = 2, L_OTHER = 4, L_WRITE = 8, L_SIGNS = 16 };              /* L_WRITE: read from a file of Write, so it needs another name; L_SIGNS: letters that Windows does not have */
#define L_ASK (L_TABLE | L_PICTURE | L_OTHER | L_SIGNS)
void rtf_read(Seq *to, u8 whole); void rtf_write(Pos a, Pos b, u8 whole);        /* whole: with the page; else a part, for the clipboard */
void docx_read(Seq *to); void docx_write(void);
void wri_read(Seq *to); void txt_read(Seq *to); void txt_write(void);
void md_read(Seq *to); void md_write(void); u8 md_fits(void);       /* Markdown; md_fits: it can hold all that the document has */
void pdf_write(void);
enum { AS_RTF, AS_DOCX, AS_TXT, AS_MD, AS_PDF }; int load(Seq *to, u8 as);     /* as: what its name says; only for text */
 int save(u8 as);     /* 0, or E_ */
extern u8 kind_read;                            /* AS_ */
void head_tab(char *s);
i32  to_num(const char *s); u32 hex_colour(const char *s);
