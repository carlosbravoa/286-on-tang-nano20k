/* script.c - a list of numbers says what to paint: the same on Linux and on the 286, for test/test16.py
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "../paint.h"
#include "../file.h"

/* a file in memory */
static u8 FAR *disk; static u32 disk_at, disk_n;
u16 mem_read(u8 *to, u16 n) { u32 k = disk_at < disk_n ? disk_n - disk_at : 0; if (k < n) n = (u16)k; fmemcpy(to, disk + (u16)disk_at, n); disk_at += n; return n; }
u16 mem_write(u8 *p, u16 n) { if (disk_at + n > 65000L) return 0; fmemcpy(disk + (u16)disk_at, p, n); disk_at += n; if (disk_at > disk_n) disk_n = disk_at; return n; }
void mem_seek(u32 to) { disk_at = to; }

static u16 sa, sb;
static void sum(u8 FAR *p, u16 n) { u16 FAR *q = (u16 FAR *)p; for (n >>= 1; n; n--) { sa += *q++; sa = sa << 1 | sa >> 15; sb += sa; } }
static u8 *colour(u8 *c, i16 a, i16 b) { c[0] = (u8)a; c[1] = (u8)((u16)a >> 8); c[2] = (u8)b; return c; }

#ifdef HOST
void script(i16 *s, u16 *out)
#else
void FAR script(i16 FAR *s, u16 FAR *out)       /* 11 numbers for each thing; four sums for each go to out */
#endif
{
    u8 c1[3], c2[3]; Brush b; u16 y, x; int i; Tile t;
    for (; s[0]; s += 11, out += 4) {
        colour(c1, s[1], s[2]);
        switch (s[0]) {
        case 1: doc_new(s[3], s[4], (u8)s[5], c1[0], c1[1], c1[2]); sel_on = 0; view_size(s[6], s[7]); zoom = s[8]; vx = s[9]; vy = s[10]; view_fix(); break;
        case 2: b.size = (u8)s[3]; b.hard = (u8)s[4]; b.op = (u8)s[5]; b.flow = (u8)s[6]; stroke_begin(&b, c1, (u8)(s[7] & 1), (u8)(s[7] >> 1), s[8], s[9]); break;
        case 3: stroke_to(s[3], s[4]); stroke_line(s[5], s[6]); stroke_more(); break;
        case 4: stroke_end(); break;
        case 5: fill_at(s[3], s[4], c1, (u8)s[5], (u8)s[6]); break;
        case 6: fill_rect(s[3], s[4], s[5], s[6], c1, (u8)s[7]); break;
        case 7: fill_ellipse(s[3], s[4], s[5], s[6], c1, (u8)s[7]); break;
        case 8: gradient(s[3], s[4], s[5], s[6], (u8)(s[7] & 1), c1, s[7] & 2 ? NULL : colour(c2, s[9], s[10]), (u8)s[8]); break;
        case 9: step_begin(); layer_add("Layer"); step_end(); break;
        case 10: merge_down(); break;
        case 11: undo(); break;
        case 12: redo(); break;
        case 13: step_begin(); doc.p[CUR_SLOT].op = (u8)s[3]; doc.p[CUR_SLOT].mode = (u8)s[4]; doc.p[CUR_SLOT].vis = (u8)s[5]; step_end(); break;
        case 14: doc.cur = (u8)((u16)s[3] % doc.n); break;
        case 15: mask_clear(sel); sel_on = (u8)s[3];
            if (sel_on) for (y = s[4]; y < (u16)s[6] && y < doc.h; y++) for (x = s[5]; x < (u16)s[7] && x < doc.w; x++) if ((t = mask_tile(sel, T_AT(x, y))) != NULL) t[(y & 63) << 6 | (x & 63)] = (u8)(x * 7 & 31 ? 255 : 100);
            break;
        case 16: clear_layer(); break;
        case 18: if (s[8]) sel_ellipse(s[3], s[4], s[5], s[6], (u8)s[7]); else sel_rect(s[3], s[4], s[5], s[6], (u8)s[7]); break;
        case 19: sel_like(s[3], s[4], (u8)s[5], (u8)s[6]); break;
        case 20: sel_lasso(s + 3, 4, (u8)((u16)s[1] % 3)); break;
        case 21: sel_invert(); break;
        case 22: move_by(s[3], s[4]); break;
        case 23: if (copy_sel((u8)s[5])) paste_at(s[3], s[4], "Pasted"); break;
        case 24: transform((u8)s[3], s[4], s[5], s[6], s[7]); break;
        case 25: { static u8 tb[768]; for (y = 0; y < 768; y++) tb[y] = (u8)(s[3] * y + s[4]); adjust(A_TABLE, tb, NULL); break; }
        case 26: { static i16 m[9]; for (y = 0; y < 9; y++) m[y] = s[1 + y]; adjust(A_MATRIX, NULL, m); break; }
        case 27: blur((u8)s[3], (u8)s[4]); break;
        case 30: disk_at = disk_n = 0; if (!disk) disk = (u8 FAR *)mem_get(65535u); i = save_as((u8)s[3]); sa = i; sb = 0; sum(disk, (u16)disk_n); out[2] = sa; out[3] = sb; out[0] = (u16)disk_n; out[1] = i; continue;
        case 31: disk_at = 0; if (!disk) break; file_size = disk_n; c1[0] = (u8)(s[3] ? load_layer() : load_new()); if (c1[0]) { out[0] = c1[0]; out[1] = 9; } break;
        case 17: for (y = 0; y < doc.h; y++) compose(y, 0, doc.w); break;
        }
        sa = 1; sb = 0; for (i = s[0] == 2 || s[0] == 3 || s[0] == 99 ? doc.h : 0; i < (int)doc.h; i++) { compose(i, 0, doc.w); sum(line, doc.w * 3); }
        out[0] = sa; out[1] = sb; if (s[0] == 99) continue;
        sa = 1; sb = 0; view_draw(0, 0, vw, vh); for (i = 0; i < (int)vh; i++) sum(view_row(i), vw); out[2] = sa; out[3] = sb;
    }
}
