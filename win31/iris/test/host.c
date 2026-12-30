/* host.c - the readers on Linux: host [-b WxH] [-f] [-m BYTES] [-q] FILE [PPM [PPM256]]
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include "../image.h"
jmp_buf img_jmp; u8 in_buf[IN_SIZE], *in_ptr, *in_end; u16 in_past; u32 in_size, in_done;
static FILE *f; static u32 used, room = 6000000; static void *all[4096]; static int nall;
void fail(int c) { longjmp(img_jmp, c); }
void poll(void) {}
void *trymem(u16 bytes) { void *p; u32 n = bytes ? bytes : 65536; if (used + n > room || nall == 4096) return NULL; used += n; p = malloc(n); memset(p, 0xA5, n); return all[nall++] = p; }
void *getmem(u16 n) { void *p = trymem(n); if (!p) fail(E_MEMORY); return p; }
u32 memleft(void) { return room - used; }
int in_fill(void)
{
    size_t n;
    in_done += in_end - in_buf; n = fread(in_buf, 1, IN_SIZE, f); in_ptr = in_buf; in_end = in_buf + n;
    if (!n) { if (in_past < 60000) in_past++; return 0; }
    return *in_ptr++;
}
void in_seek(u32 p) { if (p > in_size) p = in_size; fseek(f, p, SEEK_SET); in_done = p; in_ptr = in_end = in_buf; }
int main(int c, char **v)
{
    int i = 1, quick = 0; volatile int e; unsigned a, b; FILE *o; u16 y, x;
    for (; i < c && v[i][0] == '-'; i++) switch (v[i][1]) {
        case 'b': sscanf(v[++i], "%ux%u", &a, &b); box_w = a; box_h = b; break;
        case 'f': full_size = 1; break; case 'q': quick = 1; break; case 'm': room = atol(v[++i]); }
    for (; i < c; i += quick ? 1 : 3) {
        f = fopen(v[i], "rb"); if (!f) return 9;
        fseek(f, 0, SEEK_END); in_size = ftell(f); rewind(f);
        used = 0; in_past = 0; in_done = 0; in_ptr = in_end = in_buf; pic.w = pic.h = 0;
        if (!(e = setjmp(img_jmp))) {
            read_picture();
            if (!quick && i + 1 < c) { o = fopen(v[i + 1], "wb"); fprintf(o, "P6 %d %d 255\n", pic.w, pic.h); for (y = 0; y < pic.h; y++) fwrite(grid_row(&pic, y), 3, pic.w, o); fclose(o); }
            make_palette(MAX_COLORS); map_begin();
            { u8 *r = getmem(pic.w); o = !quick && i + 2 < c ? fopen(v[i + 2], "wb") : NULL; if (o) fprintf(o, "P6 %d %d 255\n", pic.w, pic.h);
              for (y = 0; y < pic.h; y++) { map_row(grid_row(&pic, y), r, pic.w); for (x = 0; x < pic.w; x++) { if (r[x] >= pal_n) return 8; if (o) fwrite(pal[r[x]], 3, 1, o); } }
              if (o) fclose(o); }
        }
        if (!quick) printf("%d %d %d %d %d %d %u\n", e, src_w, src_h, pic.w, pic.h, pal_n, used);
        while (nall) free(all[--nall]);
        fclose(f);
    }
    return quick ? 0 : e;
}
