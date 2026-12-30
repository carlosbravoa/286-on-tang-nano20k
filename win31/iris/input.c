/* input.c - bytes of the file, and which reader it needs
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "image.h"

u16 get16be(void) { u16 a = GETC(); return (u16)(a << 8) | GETC(); }
u32 get32be(void) { u32 a = get16be(); return a << 16 | get16be(); }
u16 get16le(void) { u16 a = GETC(); return a | (u16)GETC() << 8; }
u32 get32le(void) { u32 a = get16le(); return a | (u32)get16le() << 16; }

void in_skip(u32 n)
{
    u16 have = (u16)(in_end - in_ptr);
    if (n <= have) in_ptr += (u16)n;
    else in_seek(in_done + (u16)(in_ptr - in_buf) + n);
}

void read_picture(void)
{
    u8 a, b;
    orient = 1; out_flip = 0; out_rows = 0; src_w = src_h = 0;
    in_fill(); in_ptr = in_buf;
    if (in_end - in_buf < 8) fail(E_FORMAT);
    a = in_buf[0]; b = in_buf[1];
    if (a == 0xFF && b == 0xD8) read_jpeg();
    else if (a == 0x89 && b == 'P') read_png();
    else if (a == 'G' && b == 'I') read_gif();
    else if (a == 'B' && b == 'M') read_bmp();
    else fail(E_FORMAT);
}
