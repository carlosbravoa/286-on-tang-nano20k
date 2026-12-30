/* host.c - Lyra's players on Linux: host FILE OUT [MAX_SECONDS [SEEK_MS]] prints what it is and writes the sound (8 bits), or
   what goes to the AdLib (ms in 4 bytes, register, value).  gm.op2 has to be in the directory of the program's sources
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <ctype.h>
#include "../play.h"

static u8 *file; u32 in_size; static void *held[20000]; static int nheld; static u32 total;
u16 in_read(u32 pos, void *buf, u16 n)
{
    u32 k = pos >= in_size ? 0 : in_size - pos < n ? in_size - pos : n;
    memset(buf, 0, n); memcpy(buf, file + (k ? pos : 0), k); return (u16)k;
}
void *getmem(u32 size) { if (nheld == 20000 || (total += size) > 6000000) return NULL; return held[nheld++] = calloc(1, size ? size : 1); }

int main(int n, char **a)
{
    FILE *f = fopen(a[1], "rb"); u8 buf[2048]; char ext[8] = "", *p; u32 most, done = 0; int e, i, k;
    if (!f || n < 3) return 9;
    fseek(f, 0, SEEK_END); in_size = (u32)ftell(f); rewind(f); file = malloc(in_size + 1); in_size = (u32)fread(file, 1, in_size, f); fclose(f);
    if ((p = strrchr(a[1], '.')) != NULL) for (i = 0; i < 7 && p[i + 1]; i++) ext[i] = (char)toupper(p[i + 1]), ext[i + 1] = 0;
    { static u8 bank[6300]; char g[300]; strcpy(g, __FILE__); strcpy(strrchr(g, '/'), "/../gm.op2"); f = fopen(g, "rb"); if (!f || fread(bank, 1, 6300, f) != 6300) return 9; fclose(f); gm_bank = bank; }
    e = song_open(ext); printf("%d %d %u %u [%s] [%s]\n", e, song.kind, song.rate, song.ms, song.name, song.what);
    if (!e && song.kind == K_WAVE) {
        f = fopen(a[2], "wb"); most = (u32)(n > 3 ? atoi(a[3]) : 600) * song.rate; if (n > 4) pcm_seek((u32)atoi(a[4]));
        do { k = pcm_fill(buf, 2048); fwrite(buf, 1, k, f); done += k; } while (k == 2048 && done < most);
        fclose(f);
    }
    if (!e && song.kind == K_OPL) {
        u32 ms = 0; u16 *w = opl_list[0]; u8 r[6]; f = fopen(a[2], "wb");
        for (i = k = 0; ; k++) {
            if (k == OPL_BLOCK - 1) { k = 0; w = opl_list[++i]; if (!w) break; }
            if ((w[k] & 255) == STOP) break;
            if ((w[k] & 255) == WAIT) ms += w[k] >> 8; else if ((w[k] & 255) == LONGWAIT) ms += w[k] & 0xFF00;
            else { memcpy(r, &ms, 4); r[4] = (u8)w[k]; r[5] = (u8)(w[k] >> 8); fwrite(r, 1, 6, f); }
        }
        fclose(f); printf("%u words\n", i * (OPL_BLOCK - 1) + k);
    }
    while (nheld) free(held[--nheld]);
    free(file); return e;
}
