/* pics.c - the pictures of the cards, taken from the Solitaire (SOL.EXE) of the Windows that this runs in
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <windows.h>
#include <string.h>
#include "table.h"
#include "cards.h"
#include "narrow.h"

#define PICS 66
int cw = FULL;
static char path[144]; static u32 at[PICS]; static u16 size[PICS]; static HBITMAP pic[PICS];

static int look(void)                   /* the table of the resources in the file */
{
    HFILE f = _lopen(path, READ | OF_SHARE_DENY_NONE); u8 h[64]; u32 ne; u16 n, id; int found = 0; HGLOBAL g; u8 FAR *t, FAR *p; u8 shift;
    if (f == HFILE_ERROR) return 0;
    memset(at, 0, sizeof at); g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 8192); t = g ? GlobalLock(g) : 0;
    if (t && _lread(f, h, 64) == 64 && h[0] == 'M' && h[1] == 'Z') {
        ne = *(u32 *)(h + 60); _llseek(f, ne, 0);
        if (_lread(f, h, 64) == 64 && h[0] == 'N' && h[1] == 'E') {
            _llseek(f, ne + *(u16 *)(h + 36), 0); n = *(u16 *)(h + 38) - *(u16 *)(h + 36); if (n > 8180) n = 8180; _lread(f, t, n);      /* zeros after it */
            shift = t[0]; p = t + 2;
            while (p < t + 8160 && *(u16 FAR *)p) {
                id = *(u16 FAR *)p; n = *(u16 FAR *)(p + 2); p += 8;
                for (; n && p < t + 8160; n--, p += 12) {
                    u16 k = *(u16 FAR *)(p + 6) & 0x7FFF; u32 l = (u32)*(u16 FAR *)(p + 2) << shift;
                    if (id == 0x8002 && k < PICS && l > 1000 && l < 9000) { at[k] = (u32)*(u16 FAR *)p << shift; size[k] = (u16)l; found++; }
                }
            }
        }
    }
    if (g) { if (t) GlobalUnlock(g); GlobalFree(g); } _lclose(f);
    if (found < 64) return 0; for (id = 1; id < PICS; id++) if (!at[id]) return 0;
    return 1;
}
int pics_open(HINSTANCE inst)
{
    u16 n = GetWindowsDirectory(path, 120); if (n && path[n - 1] != '\\') path[n++] = '\\'; strcpy(path + n, "SOL.EXE"); if (look()) return 1;
    n = GetModuleFileName(inst, path, 130); while (n && path[n - 1] != '\\') n--; strcpy(path + n, "SOL.EXE"); if (look()) return 1;
    n = GetSystemDirectory(path, 120); if (n && path[n - 1] != '\\') path[n++] = '\\'; strcpy(path + n, "SOL.EXE"); return look();
}

static HBITMAP slim(HDC dc, HBITMAP b, int id)  /* without 11 of its columns */
{
    HDC a = CreateCompatibleDC(dc), c = CreateCompatibleDC(dc); HBITMAP n = CreateCompatibleBitmap(dc, SLIM, CH); int x, from = 0, to = 0, k; u8 gone[FULL + 1];
    if (a && c && n) {
        HGDIOBJ oa = SelectObject(a, b), oc = SelectObject(c, n);
        memset(gone, 0, sizeof gone); gone[35] = gone[FULL] = 1; for (k = 0; k < 5; k++) { x = out[id - 1][k]; gone[x] = gone[70 - x] = 1; }
        for (x = 0; x <= FULL; x++) if (gone[x]) { if (x > from) { BitBlt(c, to, 0, x - from, CH, a, from, 0, SRCCOPY); to += x - from; } from = x + 1; }
        SelectObject(a, oa); SelectObject(c, oc);
    } else { if (n) DeleteObject(n); n = 0; }
    if (a) DeleteDC(a); if (c) DeleteDC(c); DeleteObject(b); return n;
}
static HBITMAP load(int id)
{
    HGLOBAL g; u8 FAR *p; HFILE f; HBITMAP b = 0; HDC dc, m; u16 n = 0, k;
    if (!(g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 9000))) return 0; p = GlobalLock(g); f = _lopen(path, READ | OF_SHARE_DENY_NONE);
    if (f != HFILE_ERROR) { _llseek(f, at[id], 0); n = _lread(f, p, size[id]); _lclose(f); }
    dc = GetDC(NULL);
    if (n == size[id]) {
        if (p[0] == 12) k = p[4] == FULL && p[6] == CH && p[10] <= 4 ? 12 + (3 << p[10]) : 0;
        else k = p[0] == 40 && p[4] == FULL && p[8] == CH && p[14] <= 4 ? 40 + 4 * (p[32] ? p[32] : 1 << p[14]) : 0;
        if (k) b = CreateDIBitmap(dc, (BITMAPINFOHEADER FAR *)p, CBM_INIT, (char FAR *)p + k, (BITMAPINFO FAR *)p, DIB_RGB_COLORS);
    }
    GlobalUnlock(g); GlobalFree(g);
    if (b && ((id >= 14 && id <= 23) || (id >= 27 && id <= 36)) && (m = CreateCompatibleDC(dc)) != 0) {        /* the red ones come without their black edge */
        HGDIOBJ o = SelectObject(m, b); int i;
        PatBlt(m, 2, 0, 67, 1, BLACKNESS); PatBlt(m, 2, 95, 67, 1, BLACKNESS); PatBlt(m, 0, 2, 1, 92, BLACKNESS); PatBlt(m, 70, 2, 1, 92, BLACKNESS);
        for (i = 0; i < 4; i++) PatBlt(m, i & 1 ? 69 : 1, i & 2 ? 94 : 1, 1, 1, BLACKNESS);
        SelectObject(m, o); DeleteDC(m);
    }
    if (b && cw == SLIM) b = slim(dc, b, id);
    ReleaseDC(NULL, dc); return b;
}
int pic_in(HDC dc, int id) { if (!pic[id]) pic[id] = load(id); return pic[id] && SelectObject(dc, pic[id]); }
void pics_close(void) { int i; for (i = 0; i < PICS; i++) if (pic[i]) { DeleteObject(pic[i]); pic[i] = 0; } }
void pics_width(int w) { if (w != cw) { pics_close(); cw = w; } }
