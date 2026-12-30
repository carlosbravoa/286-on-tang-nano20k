/* iris.c - a picture viewer for Windows 3.1 on a 286: the window, the directory, the pictures made ahead
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A picture is read by the loop of messages when there is no message.  While that goes on, poll() handles the
   messages that come; if they ask for another picture, the work is given up from there.  When the picture on
   the screen is done, the next one is made too, so that an arrow shows it at once. */
#include "image.h"
#include <commdlg.h>
#include <shellapi.h>
#include <dos.h>
#include <direct.h>
#include "iris.h"
#undef NULL
#define NULL 0                                  /* for handles too */

/* ---- memory, and the file ---- */
jmp_buf img_jmp;
u8  in_buf[IN_SIZE], *in_ptr, *in_end;
u16 in_past;
u32 in_size, in_done;
static HFILE file = HFILE_ERROR;

#define MAX_HELD 1500
static u16 FAR *held;                           /* selectors of what the reader has asked for */
static u16 nheld;
#define SPARE 200000L                           /* this much stays for the rest of Windows */

void fail(int code) { longjmp(img_jmp, code); }

u32 memleft(void)
{
    u32 n = GetFreeSpace(0);
    if (n > 14000000L) n = 14000000L;
    return n > SPARE ? n - SPARE : 0;
}

static void FAR *take(u16 bytes)
{
    HGLOBAL h; void FAR *p; u32 size = bytes ? bytes : 65536L;
    if (memleft() < size || !(h = GlobalAlloc(GMEM_MOVEABLE, size))) return NULL;
    p = GlobalLock(h);
    if (!p) GlobalFree(h);
    return p;
}

static void give(void FAR *p)
{
    HGLOBAL h = (HGLOBAL)LOWORD(GlobalHandle(FP_SEG(p)));
    GlobalUnlock(h); GlobalFree(h);
}

void FAR *trymem(u16 size)
{
    void FAR *p;
    if (nheld == MAX_HELD || !(p = take(size))) return NULL;
    held[nheld++] = FP_SEG(p);
    return p;
}

void FAR *getmem(u16 size) { void FAR *p = trymem(size); if (!p) fail(E_MEMORY); return p; }

static void give_all(void) { while (nheld) give(MK_FP(held[--nheld], 0)); }

int in_fill(void)
{
    u16 n;
    in_done += (u16)(in_end - in_buf);
    n = _lread(file, in_buf, IN_SIZE); if (n > IN_SIZE) n = 0;
    in_ptr = in_buf; in_end = in_buf + n;
    if (!n) { if (in_past < 60000u) in_past++; return 0; }
    return *in_ptr++;
}

void in_seek(u32 pos)
{
    if (pos > in_size) pos = in_size;
    _llseek(file, pos, 0); in_done = pos; in_ptr = in_end = in_buf;
}

/* ---- the directory ---- */
#define MAX_FILES 4000
#define NAME 13
static char dir[80];                            /* with a backslash at the end */
static char FAR *names; static u16 nnames, cur; static i16 way = 1;
#define NAME_OF(i) (names + (i) * NAME)

/* ---- pictures that are ready ---- */
typedef struct { u8 used, error, full, ispal; u16 index, w, h, sw, sh, bw, bh, n; u8 pal[MAX_COLORS][3]; Grid g; } Slot;
#define SLOTS 4
static Slot FAR *slot[SLOTS];
static Slot FAR *shown;                         /* what is on the screen */
static u8  busy, stop, quitting, full_screen, actual, palettes, no_ahead;
static u16 loading;
static u8  few_colors;                          /* a screen of 16 colours, or fewer */
static HWND win; static HINSTANCE inst; static HMENU menu; static HPALETTE hpal_; static HACCEL accel;
static int lang = ENGLISH, panx, pany, dragx, dragy, cw, ch; static u8 dragging;
static int bar;                                 /* how long the line of progress is */
static RECT place; static u8 zoomed;            /* the window before it filled the screen */

static char *text(int id) { static char b[200]; b[0] = 0; LoadString(inst, lang + id, b, sizeof b); return b; }

static void drop_slot(Slot FAR *s)
{
    u16 i;
    if (!s->used) return;
    if (!s->error) for (i = 0; i < s->g.blocks; i++) if (s->g.b[i]) { give(s->g.b[i]); s->g.b[i] = NULL; }
    s->used = 0;
    if (shown == s) shown = NULL;
}

static u8 good(Slot FAR *s)                     /* is it as the window needs it? */
{
    if (s->error) return 1;
    if (s->full != actual) return s->w == s->sw && s->h == s->sh && s->w <= box_w && s->h <= box_h;
    if (actual || (s->bw == box_w && s->bh == box_h)) return 1;
    return s->w == s->sw && s->h == s->sh && s->w <= box_w && s->h <= box_h;
}

static Slot FAR *find(u16 index)
{
    u8 i;
    for (i = 0; i < SLOTS; i++) if (slot[i]->used && slot[i]->index == index && good(slot[i])) return slot[i];
    return NULL;
}

static u16 beside(u16 i, i16 d) { return d > 0 ? (i + 1 == nnames ? 0 : i + 1) : i ? i - 1 : nnames - 1; }

/* ---- the window ---- */
static void title(void)
{
    char b[160], n[NAME];
    if (!nnames) { SetWindowText(win, "Iris"); return; }
    lstrcpy(n, NAME_OF(cur)); AnsiLower(n);
    if (shown && shown->index == cur && !shown->error)
        wsprintf(b, "%s  (%u/%u)  %u x %u - Iris", (LPSTR)n, cur + 1, nnames, shown->sw, shown->sh);
    else wsprintf(b, shown && shown->index == cur ? "%s  (%u/%u) - Iris" : "%s  (%u/%u)  %s... - Iris", (LPSTR)n, cur + 1, nnames, (LPSTR)text(T_LOADING));
    SetWindowText(win, b);
}

static void make_hpal(void)
{
    static struct { WORD v, n; PALETTEENTRY e[MAX_COLORS]; } lp; u16 i;
    if (hpal_) { DeleteObject(hpal_); hpal_ = NULL; }
    if (!palettes || !shown || shown->error) return;
    lp.v = 0x300; lp.n = shown->n;
    for (i = 0; i < shown->n; i++) { lp.e[i].peRed = shown->pal[i][0]; lp.e[i].peGreen = shown->pal[i][1]; lp.e[i].peBlue = shown->pal[i][2]; lp.e[i].peFlags = 0; }
    hpal_ = CreatePalette((LOGPALETTE FAR *)&lp);
}

static void where(int *x, int *y)               /* the corner of the picture in the window */
{
    int w = shown->w, h = shown->h;
    if (w <= cw) { panx = 0; *x = (cw - w) / 2; } else { if (panx > w - cw) panx = w - cw; if (panx < 0) panx = 0; *x = -panx; }
    if (h <= ch) { pany = 0; *y = (ch - h) / 2; } else { if (pany > h - ch) pany = h - ch; if (pany < 0) pany = 0; *y = -pany; }
}

static void picture(HDC dc, RECT *clip)
{
    static struct { BITMAPINFOHEADER h; WORD c[256 * 2]; } bi; int x, y, top, i; Grid FAR *g = &shown->g; u16 n; HPALETTE old = NULL;
    where(&x, &y);
    if (hpal_) { old = SelectPalette(dc, hpal_, FALSE); RealizePalette(dc); }
    bi.h.biSize = sizeof bi.h; bi.h.biWidth = g->w; bi.h.biPlanes = 1; bi.h.biBitCount = 8; bi.h.biCompression = BI_RGB; bi.h.biClrUsed = 0;
    for (i = 0; i < 256; i++) {
        if (hpal_) bi.c[i] = i < shown->n ? i : 0;
        else { RGBQUAD *q = (RGBQUAD *)bi.c + i; u8 FAR *p = shown->pal[i < shown->n ? i : 0]; q->rgbRed = p[0]; q->rgbGreen = p[1]; q->rgbBlue = p[2]; q->rgbReserved = 0; }
    }
    SetStretchBltMode(dc, COLORONCOLOR);
    top = y + g->h;                             /* the last rows are in the first block */
    for (i = 0; i < (int)g->blocks; i++) {
        n = i == (int)g->blocks - 1 ? g->h - i * g->rpb : g->rpb; top -= n;
        if (top >= clip->bottom || top + (int)n <= clip->top) continue;
        bi.h.biHeight = n; bi.h.biSizeImage = (DWORD)n * g->stride;
        SetDIBitsToDevice(dc, x, top, g->w, n, 0, 0, 0, n, g->b[i], (BITMAPINFO *)&bi, hpal_ ? DIB_PAL_COLORS : DIB_RGB_COLORS);
    }
    if (old) SelectPalette(dc, old, FALSE);
}

static void paint(HDC dc, RECT *clip)
{
    int x, y; HBRUSH black = GetStockObject(BLACK_BRUSH); RECT r; char *t;
    if (shown && !shown->error) {
        where(&x, &y);
        r.left = 0; r.right = cw; r.top = 0; r.bottom = y; if (y > 0) FillRect(dc, &r, black);
        r.top = y + shown->h; r.bottom = ch; if (r.top < ch) FillRect(dc, &r, black);
        r.top = y > 0 ? y : 0; r.bottom = y + shown->h; r.right = x; if (x > 0) FillRect(dc, &r, black);
        r.left = x + shown->w; r.right = cw; if (r.left < cw) FillRect(dc, &r, black);
        picture(dc, clip);
    } else {
        SetRect(&r, 0, 0, cw, ch); FillRect(dc, &r, black);
        if (nnames && !shown) return;
        t = text(shown ? T_ERROR + shown->error : T_HINT);
        SetTextColor(dc, RGB(192, 192, 192)); SetBkMode(dc, TRANSPARENT);
        DrawText(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    bar = 0;
}

static void progress(void)                      /* a line at the bottom grows with what has been read */
{
    int n; HDC dc; HBRUSH b;
    if (loading != cur || !in_size) return;
    n = (int)((in_done + (u16)(in_ptr - in_buf)) / (in_size / cw + 1)); if (n > cw) n = cw;
    if (n < bar + 8) return;
    dc = GetDC(win); b = SelectObject(dc, GetStockObject(WHITE_BRUSH));
    PatBlt(dc, bar, ch - 3, n - bar, 3, PATCOPY); SelectObject(dc, b); ReleaseDC(win, dc); bar = n;
}

static void show(Slot FAR *s)
{
    HDC dc; RECT r;
    if (shown == s) { title(); return; }
    /* black first: the colours change before the points do */
    if (palettes) { dc = GetDC(win); GetClientRect(win, &r); FillRect(dc, &r, GetStockObject(BLACK_BRUSH)); ReleaseDC(win, dc); }
    shown = s; panx = pany = 0; make_hpal(); title();
    if (s && !s->error && actual) { panx = ((int)s->w - cw) / 2; pany = ((int)s->h - ch) / 2; }
    InvalidateRect(win, NULL, FALSE); UpdateWindow(win);
}

/* ---- reading a picture ---- */
void poll(void)
{
    MSG m;
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) { PostQuitMessage(m.wParam); quitting = 1; break; }
        if (!TranslateAccelerator(win, accel, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
    }
    if (quitting || stop) fail(E_STOP);
    progress();
}

static void changed(void)                       /* another picture is wanted, or another size */
{
    Slot FAR *s;
    if (!nnames) { show(NULL); return; }
    s = find(cur);
    if (s) show(s); else title();
    if (busy && loading != cur && (!s || (loading != beside(cur, 1) && loading != beside(cur, -1)))) stop = 1;
}

static Slot FAR *room_for(u16 index)
{
    Slot FAR *s, FAR *best = NULL; u8 i; u16 d, most = 0;
    for (i = 0; i < SLOTS; i++) if (slot[i]->used && slot[i]->index == index && slot[i] != shown) drop_slot(slot[i]);
    for (i = 0; i < SLOTS; i++) {
        s = slot[i];
        if (!s->used) return s;
        if (s == shown) continue;
        d = s->index > cur ? s->index - cur : cur - s->index; if (d > nnames - d) d = nnames - d;
        if (d >= most) { most = d; best = s; }
    }
    drop_slot(best);
    return best;
}

static void load(u16 index)
{
    static const u8 vga[16][3] = { {0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},{128,128,128},
        {192,192,192},{255,0,0},{0,255,0},{255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255} };
    static Slot FAR *s; static u8 tries, part; static u16 y, i, n; static volatile int e; char path[100];
    tries = 0;
again:
    s = room_for(index);
    s->index = index; s->error = 0; s->g.blocks = 0; s->bw = box_w; s->bh = box_h; s->full = full_size = actual;
    loading = index; busy = 1; stop = 0; part = 0; nheld = 0; bar = 0; pic.w = 0;
    in_past = 0; in_done = 0; in_ptr = in_end = in_buf;
    lstrcpy(path, dir); lstrcat(path, NAME_OF(index));
    file = _lopen(path, OF_READ | OF_SHARE_DENY_WRITE);
    if (file == HFILE_ERROR) e = E_OPEN;
    else {
        in_size = _llseek(file, 0, 2); _llseek(file, 0, 0);
        e = setjmp(img_jmp);
        if (!e) read_picture();
        _lclose(file); file = HFILE_ERROR;
        if (e == E_DATA && pic.w && out_rows > 7) { e = 0; part = 1; }          /* what there is of it */
    }
    if (!e) {
        e = setjmp(img_jmp);
        if (!e) {
            if (few_colors) fixed_palette(vga[0], 16); else make_palette(MAX_COLORS);
            map_begin();
            s->w = pic.w; s->h = pic.h; s->sw = src_w; s->sh = src_h; s->n = pal_n;
            for (i = 0; i < pal_n; i++) { s->pal[i][0] = pal[i][0]; s->pal[i][1] = pal[i][1]; s->pal[i][2] = pal[i][2]; }
            s->g.w = pic.w; s->g.h = pic.h; s->g.stride = (pic.w + 3) & ~3; s->g.rpb = 65000u / s->g.stride;
            n = (pic.h + s->g.rpb - 1) / s->g.rpb; if (n > MAX_BLOCKS) fail(E_SIZE);
            s->used = 1;
            for (i = 0; i < n; i++) {
                s->g.b[i] = take((i == n - 1 ? pic.h - i * s->g.rpb : s->g.rpb) * s->g.stride);
                if (!s->g.b[i]) fail(E_MEMORY);
                s->g.blocks = i + 1;
            }
            for (y = 0; y < pic.h; y++) {       /* the last row first, as in a DIB */
                i = pic.h - 1 - y;
                map_row(grid_row(&pic, y), s->g.b[i / s->g.rpb] + (i % s->g.rpb) * s->g.stride, pic.w);
                if (!(y & 7)) poll();
            }
        }
    }
    give_all(); busy = 0;
    if (e) drop_slot(s);
    if (e == E_STOP) return;
    if (e == E_MEMORY && !tries) {              /* once more without the other pictures */
        if (index != cur) { no_ahead = 1; return; }
        tries = 1;
        if (shown) show(NULL);
        for (i = 0; i < SLOTS; i++) drop_slot(slot[i]);
        goto again;
    }
    s->error = (u8)e; s->used = 1;
    if (index == cur) changed();
}

static u8 work(void)
{
    u16 a, b;
    if (!nnames || IsIconic(win) || !cw || !ch) return 0;
    if (!find(cur)) { load(cur); return 1; }
    if (no_ahead || actual || nnames < 2) return 0;     /* at full size there may be no room for two */
    a = beside(cur, way); b = beside(cur, -way);
    if (!find(a)) { load(a); return 1; }
    if (!find(b)) { load(b); return 1; }
    return 0;
}

/* ---- which pictures there are ---- */
static u8 is_picture(char FAR *n)
{
    static const char e[] = "JPG JPE JFI PNG GIF BMP DIB RLE "; const char *p; char FAR *d;
    for (d = n; *d && *d != '.'; d++) ;
    if (!*d) return 0;
    for (p = e; *p; p += 4) if (d[1] == p[0] && d[2] == p[1] && d[3] == p[2]) return 1;
    return 0;
}

static int order(char FAR *a, char FAR *b)      /* names as people sort them: IMG2 before IMG10 */
{
    u32 x, y;
    for (;;) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            for (x = 0; *a >= '0' && *a <= '9'; a++) x = x * 10 + (*a - '0');
            for (y = 0; *b >= '0' && *b <= '9'; b++) y = y * 10 + (*b - '0');
            if (x != y) return x < y ? -1 : 1;
            continue;
        }
        if (*a != *b) return (u8)*a < (u8)*b ? -1 : 1;
        if (!*a) return 0;
        a++; b++;
    }
}

static void copy(char *to, char FAR *from, int most)     /* lstrcpyn: early versions of Windows 3.1 do not have it */
{
    while (--most && *from) *to++ = *from++;
    *to = 0;
}

static void open_path(char FAR *path)           /* a file, or a directory */
{
    struct find_t f; char b[100], want[NAME], t[NAME]; u16 i, j, gap, k; char *p, *q; u8 isdir;
    copy(b, path, 80); AnsiUpper(b);
    for (p = b; *p == ' ' || *p == '"'; p++) ;
    for (q = p + strlen(p); q > p && (q[-1] == ' ' || q[-1] == '"'); ) *--q = 0;
    if (!*p) return;
    want[0] = 0;
    isdir = q[-1] == '\\' || q[-1] == ':' || (!_dos_findfirst(p, _A_SUBDIR | _A_RDONLY, &f) && (f.attrib & _A_SUBDIR));
    if (isdir) { if (q[-1] != '\\' && q[-1] != ':') { *q++ = '\\'; *q = 0; } }
    else {
        for (q = p + strlen(p); q > p && q[-1] != '\\' && q[-1] != ':'; q--) ;
        copy(want, q, NAME); *q = 0;
    }
    if (p[0] && p[1] == ':' && p[2] == '\\') lstrcpy(dir, p);
    else if (p[0] && p[1] == ':') { _getdcwd(p[0] - 'A' + 1, dir, 66); if (dir[strlen(dir) - 1] != '\\') strcat(dir, "\\"); lstrcat(dir, p + 2); }
    else {
        getcwd(dir, 66); if (dir[strlen(dir) - 1] != '\\') strcat(dir, "\\");
        if (p[0] == '\\') lstrcpy(dir + 2, p); else lstrcat(dir, p);
    }
    if (busy) stop = 1;
    show(NULL);
    for (i = 0; i < SLOTS; i++) drop_slot(slot[i]);
    nnames = 0; cur = 0; no_ahead = 0; way = 1;
    lstrcpy(b, dir); strcat(b, "*.*");
    if (!_dos_findfirst(b, _A_RDONLY, &f)) do {
        strupr(f.name);
        if (nnames < MAX_FILES && (is_picture(f.name) || !strcmp(f.name, want))) lstrcpy(NAME_OF(nnames++), f.name);
    } while (!_dos_findnext(&f));
    if (want[0]) {                              /* it is not there: say so */
        for (i = 0; i < nnames && lstrcmp(NAME_OF(i), want); i++) ;
        if (i == nnames && nnames < MAX_FILES) lstrcpy(NAME_OF(nnames++), want);
    }
    for (gap = nnames / 2; gap; gap /= 2) for (i = gap; i < nnames; i++) {
        lstrcpy(t, NAME_OF(i));
        for (j = i; j >= gap && order(NAME_OF(j - gap), t) > 0; j -= gap) _fmemcpy(NAME_OF(j), NAME_OF(j - gap), NAME);
        lstrcpy(NAME_OF(j), t);
    }
    for (k = 0; k < nnames; k++) if (!lstrcmp(NAME_OF(k), want)) cur = k;
    changed();
    InvalidateRect(win, NULL, FALSE);
}

static void ask(void)
{
    static char name[100], filter[160], last[80]; OPENFILENAME o; char *p;
    memset(&o, 0, sizeof o); name[0] = 0;
    lstrcpy(filter, text(T_FILTER)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
    lstrcpy(last, dir); if (strlen(last) > 3) last[strlen(last) - 1] = 0;
    o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = filter; o.nFilterIndex = 1; o.lpstrFile = name; o.nMaxFile = sizeof name;
    o.lpstrInitialDir = last[0] ? last : NULL; o.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST;
    if (GetOpenFileName(&o)) open_path(name);
}

/* ---- */
static void new_box(void)
{
    RECT r;
    GetClientRect(win, &r); cw = r.right; ch = r.bottom;
    if (cw && ch) { box_w = cw; box_h = ch; }
    if (busy && !actual) stop = 1;
    no_ahead = 0;
}

static void checks(void)
{
    CheckMenuItem(menu, M_FIT, actual ? MF_UNCHECKED : MF_CHECKED); CheckMenuItem(menu, M_ACTUAL, actual ? MF_CHECKED : MF_UNCHECKED);
}

static void set_full(u8 on)
{
    static u8 changing;
    if (on == full_screen || changing) return;
    changing = 1; full_screen = on;
    if (on) {
        zoomed = IsZoomed(win) != 0; if (zoomed) ShowWindow(win, SW_SHOWNORMAL);
        GetWindowRect(win, &place);             /* early versions of Windows 3.1 have no GetWindowPlacement */
        SetMenu(win, NULL);
        SetWindowLong(win, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN);
        SetWindowPos(win, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_FRAMECHANGED);
        ShowCursor(FALSE);
    } else {
        SetWindowLong(win, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN);
        SetMenu(win, menu);
        SetWindowPos(win, 0, place.left, place.top, place.right - place.left, place.bottom - place.top, SWP_NOZORDER | SWP_FRAMECHANGED);
        if (zoomed) ShowWindow(win, SW_SHOWMAXIMIZED);
        ShowCursor(TRUE);
    }
    changing = 0;
    new_box(); changed(); InvalidateRect(win, NULL, FALSE);
}

static void pan(int dx, int dy)
{
    int x0, y0, x1, y1;
    if (!shown || shown->error) return;
    where(&x0, &y0); panx += dx; pany += dy; where(&x1, &y1);
    if (x0 == x1 && y0 == y1) return;
    ScrollWindow(win, x1 - x0, y1 - y0, NULL, NULL); UpdateWindow(win);
}

static void files(void)
{
    static const char *const e[] = { "jpg", "jpe", "png", "gif" }; char me[90], line[100]; u8 i;
    GetModuleFileName(inst, me, sizeof me);
    for (i = 0; i < 4; i++) { wsprintf(line, "%s ^.%s", (LPSTR)me, (LPSTR)e[i]); WriteProfileString("Extensions", e[i], line); }
    SendMessage(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM)(LPSTR)"Extensions");
    MessageBox(win, text(T_FILES), "Iris", MB_OK | MB_ICONINFORMATION);
}

BOOL FAR PASCAL __export about(HWND d, UINT m, WPARAM w, LPARAM l)
{
    (void)l;
    if (m == WM_INITDIALOG) return TRUE;
    if (m == WM_COMMAND && (w == IDOK || w == IDCANCEL)) { EndDialog(d, 0); return TRUE; }
    return FALSE;
}

static void language(void)                      /* the other one, also from the next start on */
{
    HMENU old = menu;
    lang = lang == ENGLISH ? SPANISH : ENGLISH;
    menu = LoadMenu(inst, MAKEINTRESOURCE(lang)); checks();
    if (!full_screen) SetMenu(win, menu);
    DestroyMenu(old);
    WritePrivateProfileString("Iris", "Language", lang == SPANISH ? "es" : "en", "IRIS.INI");
    title(); InvalidateRect(win, NULL, FALSE);
}

static void command(u16 id)
{
    FARPROC p;
    switch (id) {
    case M_OPEN: if (full_screen) set_full(0); ask(); break;
    case M_NEXT: if (nnames) { way = 1; cur = beside(cur, 1); no_ahead = 0; changed(); } break;
    case M_PREV: if (nnames) { way = -1; cur = beside(cur, -1); no_ahead = 0; changed(); } break;
    case M_FIRST: way = 1; cur = 0; no_ahead = 0; changed(); break;
    case M_LAST: way = -1; cur = nnames ? nnames - 1 : 0; no_ahead = 0; changed(); break;
    case M_TOGGLE: case M_FIT: case M_ACTUAL:
        id = id == M_TOGGLE ? !actual : id == M_ACTUAL;
        if (id != actual) { actual = (u8)id; if (busy) stop = 1; checks(); no_ahead = 0; changed(); }
        break;
    case M_FULL: set_full(!full_screen); break;
    case M_ESC: if (full_screen) set_full(0); break;
    case M_FILES: files(); break;
    case M_LANGUAGE: language(); break;
    case M_ABOUT: p = MakeProcInstance((FARPROC)about, inst); DialogBox(inst, MAKEINTRESOURCE(lang), win, (DLGPROC)p); FreeProcInstance(p); break;
    case M_EXIT: SendMessage(win, WM_CLOSE, 0, 0); break;
    }
}

static int colors_again(HWND w)                 /* another window has changed the colours, or they are ours again */
{
    HDC dc; HPALETTE old; int n;
    if (!hpal_) return 0;
    dc = GetDC(w); old = SelectPalette(dc, hpal_, FALSE); n = RealizePalette(dc); SelectPalette(dc, old, FALSE); ReleaseDC(w, dc);
    if (n) InvalidateRect(w, NULL, FALSE);
    return n;
}

LRESULT FAR PASCAL __export wndproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; char b[100]; int d;
    switch (m) {
    case WM_COMMAND: command(p); return 0;
    case WM_KEYDOWN:
        if (GetKeyState(VK_CONTROL) < 0) {
            d = 64;
            if (p == VK_LEFT) pan(-d, 0); else if (p == VK_RIGHT) pan(d, 0); else if (p == VK_UP) pan(0, -d); else if (p == VK_DOWN) pan(0, d);
        }
        return 0;
    case WM_LBUTTONDOWN: dragging = 1; dragx = (int)LOWORD(l); dragy = (int)HIWORD(l); SetCapture(w); return 0;
    case WM_MOUSEMOVE:
        if (dragging) { int x = (int)LOWORD(l), y = (int)HIWORD(l); pan(dragx - x, dragy - y); dragx = x; dragy = y; }
        return 0;
    case WM_LBUTTONUP: if (dragging) { dragging = 0; ReleaseCapture(); } return 0;
    case WM_LBUTTONDBLCLK: command(M_FULL); return 0;
    case WM_SIZE: if (p != SIZE_MINIMIZED && win) { new_box(); if (nnames) changed(); InvalidateRect(w, NULL, FALSE); } return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &ps); paint(ps.hdc, &ps.rcPaint); EndPaint(w, &ps); return 0;
    case WM_QUERYNEWPALETTE: return colors_again(w);
    case WM_PALETTECHANGED: if ((HWND)p != w) colors_again(w); return 0;
    case WM_DROPFILES:
        DragQueryFile((HDROP)p, 0, b, sizeof b); DragFinish((HDROP)p); open_path(b); return 0;
    case WM_DESTROY: quitting = 1; PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, m, p, l);
}

int PASCAL WinMain(HINSTANCE h, HINSTANCE before, LPSTR line, int how)
{
    WNDCLASS c; MSG m; HDC dc; char b[8]; u8 i; int x, y;
    inst = h;
    GetPrivateProfileString("Iris", "Language", "en", b, sizeof b, "IRIS.INI");
    if (!lstrcmpi(b, "es")) lang = SPANISH;
    if (!before) {
        memset(&c, 0, sizeof c);
        c.style = CS_DBLCLKS; c.lpfnWndProc = wndproc; c.hInstance = h; c.hIcon = LoadIcon(h, MAKEINTRESOURCE(1));
        c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "Iris";
        if (!RegisterClass(&c)) return 1;
    }
    for (i = 0; i < SLOTS; i++) { slot[i] = take(sizeof(Slot)); if (!slot[i]) return 1; _fmemset(slot[i], 0, sizeof(Slot)); }
    names = take(MAX_FILES * NAME); held = take(MAX_HELD * 2); if (!names || !held) return 1;
    menu = LoadMenu(h, MAKEINTRESOURCE(lang)); accel = LoadAccelerators(h, MAKEINTRESOURCE(1));
    dc = GetDC(NULL);
    palettes = (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) != 0;
    few_colors = !palettes && GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 9;
    ReleaseDC(NULL, dc);
    x = GetSystemMetrics(SM_CXSCREEN); y = GetSystemMetrics(SM_CYSCREEN);
    checks();
    win = CreateWindow("Iris", "Iris", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x / 16, y / 16, x - x / 8, y - y / 8, NULL, menu, h, NULL);
    if (!win) return 1;
    DragAcceptFiles(win, TRUE);
    ShowWindow(win, how); new_box(); UpdateWindow(win);
    if (*line) open_path(line);
    for (;;) {
        if (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) break;
            if (!TranslateAccelerator(win, accel, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
        } else if (quitting || !work()) WaitMessage();
    }
    if (hpal_) DeleteObject(hpal_);
    if (!IsWindow(win) && full_screen) DestroyMenu(menu);
    for (i = 0; i < SLOTS; i++) { drop_slot(slot[i]); give(slot[i]); }
    give(names); give(held);
    return m.wParam;
}
