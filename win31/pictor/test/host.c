/* host.c - Pictor's engine on Linux, as a library for test/engine.py: gcc -DHOST -shared -fPIC
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include "../paint.h"
u32 room = 100000000, used;                     /* how much there may be */
void *mem_get(u16 size) { u32 n = size == 65535 ? 65536 : size; u32 *p; if (used + n > room) return NULL; p = malloc(n + 16); if (!p) return NULL; memset(p, 0xA5, n + 16); p[0] = n; used += n; return p + 4; }
void mem_free(void *p) { u32 *q = (u32 *)p - 4; used -= q[0]; memset(p, 0x5A, q[0]); free(q); }
int start(void) { dirty_none(); return doc_init() && brush_init() && view_init(6); }
void image(u8 *out) { u16 y; for (y = 0; y < doc.h; y++) { compose(y, 0, doc.w); memcpy(out + (u32)y * doc.w * 3, line, doc.w * 3); } }
void layer(u8 slot, u8 *out) { u16 x, y; for (y = 0; y < doc.h; y++) for (x = 0; x < doc.w; x++) { Tile t = grid[slot][T_AT(x, y)]; u8 *o = out + ((u32)y * doc.w + x) * 4; if (t) memcpy(o, t + ((y & 63) << 8 | (x & 63) << 2), 4); else memset(o, 0, 4); } }
void window(u8 *out) { u16 y; for (y = 0; y < vh; y++) memcpy(out + (u32)y * vw, view_row(y), vw); }
void test_select(int x0, int y0, int x1, int y1)
{
    int x, y; Tile t;
    for (y = MAX(0, MIN(y0, y1)); y < MIN(doc.h, MAX(y0, y1)); y++) for (x = MAX(0, MIN(x0, x1)); x < MIN(doc.w, MAX(x0, x1)); x++)
        if ((t = mask_tile(sel, T_AT(x, y))) != NULL) t[(y & 63) << 6 | (x & 63)] = (x * 7 & 31) ? 255 : 100;
}
int working(u16 at, u16 of) { (void)at; (void)of; return 0; }
void get_select(u8 *o) { u16 x, y; for (y = 0; y < doc.h; y++) for (x = 0; x < doc.w; x++) { Tile t = sel[T_AT(x, y)]; *o++ = t ? t[(y & 63) << 6 | (x & 63)] : 0; } }
void put_layer(u8 slot, u8 *s) { u16 x, y; step_begin(); for (y = 0; y < doc.h; y++) for (x = 0; x < doc.w; x++, s += 4) { Tile t; if (!s[3]) continue; t = touch(slot, T_AT(x, y)); memcpy(t + ((y & 63) << 8 | (x & 63) << 2), s, 4); } step_end(); }
#include "../file.h"
static FILE *file; u32 file_size; u32 memleft(void) { return room > used ? room - used : 0; }
u16 mem_read(u8 *, u16); u16 mem_write(u8 *, u16); void mem_seek(u32);
u16 file_read(u8 *p, u16 n) { return !file ? mem_read(p, n) : (u16)fread(p, 1, n, file); }
u16 file_write(u8 *p, u16 n) { return !file ? mem_write(p, n) : (u16)fwrite(p, 1, n, file); }
void file_seek(u32 to) { if (!file) mem_seek(to); else fseek(file, to, SEEK_SET); }
int load(const char *name, int as) { int e; if (!(file = fopen(name, "rb"))) return -1; fseek(file, 0, SEEK_END); file_size = ftell(file); fseek(file, 0, SEEK_SET); e = as ? load_layer() : load_new(); fclose(file); file = NULL; return e; }
int save(const char *name, int as) { int e; if (!(file = fopen(name, "wb"))) return -1; e = save_as((u8)as); fclose(file); file = NULL; return e; }
