/* file.h - reading and writing files.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
/* of the window, or of the tests: one file at a time */
u16  file_read(u8 *to, u16 n);
u16  file_write(u8 *from, u16 n);
void file_seek(u32 to);
extern u32 file_size;

/* load.c */
void give_to(u8 n); u8 held_now(void);  /* the memory taken with getmem, but for the first n */
extern const u16 lbase[29], dbase[30]; extern const u8 lext[29];       /* png.c: the lengths and distances of deflate */
int  load_new(void);                    /* the file as a new picture, with its layers if it has any; 0, or E_ and what went wrong */
int  load_layer(void);                  /* in the middle of this picture, on a new layer */
extern u16 load_w, load_h;              /* the size that it has in the file; 0: nothing has changed */

/* save.c: 0, or what went wrong */
enum { AS_PNG, AS_BMP, AS_ORA };
int  save_as(u8 kind);
