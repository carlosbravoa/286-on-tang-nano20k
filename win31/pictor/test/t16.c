/* t16.c - a program with only the engine, for test/test16.py: it is not run, its routines are called one by one
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "../paint.h"
#include "../file.h"
u32 file_size;
u16 mem_read(u8 *, u16); u16 mem_write(u8 *, u16); void mem_seek(u32);
u16 file_read(u8 *p, u16 n) { return mem_read(p, n); }
u16 file_write(u8 *p, u16 n) { return mem_write(p, n); }
void file_seek(u32 to) { mem_seek(to); }
u32 memleft(void) { return 5000000L; }
void FAR *mem_get(u16 size)
{
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, size == 65535u ? 65536L : (DWORD)size);
    return h ? GlobalLock(h) : NULL;
}
void mem_free(void FAR *p) { HGLOBAL h = (HGLOBAL)LOWORD(GlobalHandle(FP_SEG(p))); GlobalUnlock(h); GlobalFree(h); }
int FAR start(void) { dirty_none(); return doc_init() && brush_init() && view_init(6); }
extern void FAR script(i16 FAR *s, u16 FAR *out);
int PASCAL WinMain(HINSTANCE h, HINSTANCE b, LPSTR l, int n) { if (start()) script((i16 FAR *)l, (u16 FAR *)l); return 0; }
int working(u16 at, u16 of) { return at > of; }
