/* song.c - what kind of music is in a file
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

Song song;
u16  want_rate = 22050;
u8   in_buf[IN_BUF];
u16  (*pcm_fill)(u8 FAR *out, u16 n);
void (*pcm_seek)(u32 ms);

void song_title(const u8 *p, u16 n)
{
    u16 i;
    for (i = 0; i < n && i < sizeof song.name - 1 && p[i]; i++) song.name[i] = p[i] < 32 ? ' ' : (char)p[i];
    while (i && song.name[i - 1] == ' ') i--;
    song.name[i] = 0;
}

int song_open(const char *ext)
{
    u8 *b = in_buf; int e;
    memset(&song, 0, sizeof song); in_read(0, b, 64); 
    if (!memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4)) e = wav_open();
    else if (!memcmp(b + 0x2C, "SCRM", 4)) e = s3m_open();
    else if (!memcmp(b, "MThd", 4) || (!memcmp(b, "RIFF", 4) && !memcmp(b + 8, "RMID", 4))) e = mid_open();
    else if (!memcmp(b, "MUS\032", 4)) e = mus_open();
    else if (!memcmp(b, "CTMF", 4)) e = cmf_open();
    else if (!memcmp(b, "DBRAWOPL", 8)) e = dro_open();
    else if (!memcmp(b, "Vgm ", 4)) e = vgm_open();
    else if (!strcmp(ext, "IMF")) e = imf_open(560);
    else if (!strcmp(ext, "WLF")) e = imf_open(700);
    else e = mod_open();
    if (e) song.kind = K_NONE;
    return e;
}
