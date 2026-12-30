/* table.c - the window of the card games.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
   Everything is drawn on a picture of the table in memory (board) and copied from there; cards that move are laid over a copy of a part of it. */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "table.h"
#include "cards.h"

#define GREEN RGB(0, 128, 0)
#define SPR_H 400                       /* the cards that move */
#define MIX_W (CW + 64)
#define MIX_H (SPR_H + 60)
static HINSTANCE inst; static HWND win; static HMENU menu; static HDC wdc, bdc, cdc, sdc, mdc; static HBITMAP board, spr, mix, none; static HBRUSH green; static HPEN dark, lit;
static int lang = ENGLISH, W, H, low[PILES]; static u8 back, animate = 1, over, counted; static char name[16], ini[20], saved[144];
static u8 mark[PILES], hide[PILES];     /* shown inverted from this card on (NONE: none); so many at the end not drawn, they are in the air */
static u8 sel = NONE, sel_i, hinted; static u16 hint_k;
static char *text(int id) { static char b[260]; b[0] = 0; LoadString(inst, lang + id, b, sizeof b); return b; }
static int say(int id, int how) { char b[260]; strcpy(b, text(id)); return MessageBox(win, b, text(T_NAME), how); }
static int get_ini(char *k, int d) { return GetPrivateProfileInt(name, k, d, ini); }
static void put_ini(char *k, int v) { char b[8]; wsprintf(b, "%d", v); WritePrivateProfileString(name, k, b, ini); }

/* ---- drawing ---- */
static void spot(u8 p, Spot *s) { g_spot(p, W, H, CW, CH, s); }
static void where(u8 p, u8 i, int *x, int *y)   /* card i of a pile */
{
    Spot s; u8 k; spot(p, &s); *x = s.x; *y = s.y;
    if (s.place == PLAIN) for (k = 0; k < i; k++) *y += card[p][k] & DOWN ? s.down : s.up;
    else if (s.place == STACK) *x += i / 10 * s.dx;
}
static int cut_l, cut_r = 32767;        /* only what is between these is drawn: piles may cover a part of the one on their left */
static void put(HDC dc, int x, int y, int w, int h, int sx, int sy, u32 r)
{
    if (x < cut_l) { sx += cut_l - x; w -= cut_l - x; x = cut_l; } if (w > cut_r - x) w = cut_r - x; if (w > 0) BitBlt(dc, x, y, w, h, cdc, sx, sy, r);
}
static void draw(HDC dc, int x, int y, u8 c, int h, u8 inv)     /* h: rows that are seen.  The corners are round */
{
    u32 r = inv ? NOTSRCCOPY : SRCCOPY; int end = h; if (!pic_in(cdc, c & DOWN ? 54 + back : c + 1)) return;
    if (h >= CH) { end = CH - 2; put(dc, x + 1, y + CH - 2, CW - 2, 1, 1, CH - 2, r); put(dc, x + 2, y + CH - 1, CW - 4, 1, 2, CH - 1, r); }
    put(dc, x + 2, y, CW - 4, 1, 2, 0, r); put(dc, x + 1, y + 1, CW - 2, 1, 1, 1, r); put(dc, x, y + 2, CW, end - 2, 0, 2, r);
}
static void show(int l, int t, int r, int b)
{
    if (l < 0) l = 0; if (t < 0) t = 0; if (r > W) r = W; if (b > H) b = H; if (l < r && t < b) BitBlt(wdc, l, t, r - l, b - t, bdc, l, t, SRCCOPY);
}
static void outline(u8 p, Spot *s)              /* of a pile without cards */
{
    HGDIOBJ op = SelectObject(bdc, mark[p] != NONE ? lit : dark), ob = SelectObject(bdc, green); int w = CW; Spot a, b;
    if (s->place == PLAIN) { spot(0, &a); spot(1, &b); w = min(CW, b.x - a.x - 2); }
    IntersectClipRect(bdc, cut_l, 0, cut_r, H);
    RoundRect(bdc, s->x, s->y, s->x + w, s->y + CH, 6, 6); SelectClipRgn(bdc, NULL); SelectObject(bdc, op); SelectObject(bdc, ob);
}
static void column(u8 p, Spot *s, int seen)     /* the cards of a pile, but not those that end above seen */
{
    int y = s->y, d; u8 i, n = count[p] - hide[p];
    for (i = 0; i < n; i++, y += d) { d = card[p][i] & DOWN ? s->down : s->up; if (!i || i + 1 == n || y + d + 2 > seen) draw(bdc, s->x, y, card[p][i], i + 1 == n ? CH : d + 2, mark[p] <= i); }
}
static u8 whole;                                /* everything is being painted, from left to right */
static void paint_pile(u8 p, u8 now)            /* now: on the window too */
{
    Spot s; int x, y, bottom, l, r; RECT q; u8 i, n = count[p] - hide[p]; spot(p, &s); l = s.x; r = s.x + CW;
    if (s.place == ROW) { p = g_home; spot(p, &s); l = s.x; r = s.x + 7 * 20 + CW; } else if (s.place == STACK) l += 4 * s.dx;
    bottom = s.y + CH; if (s.place == PLAIN && n) { where(p, n - 1, &x, &y); if (y + CH > bottom) bottom = y + CH; }
    q.left = l; q.right = r; q.top = s.y; q.bottom = low[p] > bottom ? low[p] : bottom; low[p] = bottom; if (!whole) FillRect(bdc, &q, green);
    if (s.place == ROW) { for (i = p; i < n_piles; i++) if (count[i] > hide[i]) draw(bdc, s.x + (i - p) * 20, s.y, card[i][0], CH, mark[i] != NONE); }
    else if (s.place == STACK) for (i = 0; i < n; i += 10) draw(bdc, s.x + i / 10 * s.dx, s.y, card[p][i], CH, mark[p] <= i);
    else if (s.place == PLAIN) {                /* the piles beside it may share a strip with it: the left one is under it, the right one over it */
        Spot a, b; u8 has_a = 0, has_b = 0; if (p && !whole) { spot(p - 1, &a); has_a = a.x + CW > l; } if (p + 1 < n_cols && !whole) { spot(p + 1, &b); has_b = b.x < r; }
        cut_l = l; cut_r = r; if (!n) outline(p, &s); if (has_b && count[p + 1] == hide[p + 1]) outline(p + 1, &b);
        if (has_a) column(p - 1, &a, n ? bottom - 4 : 0); column(p, &s, 0); if (has_b) column(p + 1, &b, 0); cut_l = 0; cut_r = 32767;
    } else {
        if (n) draw(bdc, s.x, s.y, card[p][n - 1], CH, mark[p] < n);
        else {
            outline(p, &s);
            if (s.place == HEAP && p >= g_home && pic_in(cdc, (p - g_home) * 13 + 3)) BitBlt(bdc, s.x + CW / 2 - 11, s.y + 36, 22, 24, cdc, CW / 2 - 11, 36, SRCAND);        /* its suit, from the middle of a three */
        }
    }
    if (now) show(q.left, q.top, q.right, q.bottom);
}
static void paint_all(void)
{
    RECT r; u8 p, k; HCURSOR c = SetCursor(LoadCursor(NULL, IDC_WAIT)); if (!board) return; r.left = r.top = 0; r.right = W; r.bottom = H; FillRect(bdc, &r, green); memset(low, 0, sizeof low);
    whole = 1; for (k = 0; k < 2; k++) for (p = 0; p < n_piles; p++) { Spot s; spot(p, &s); if ((s.place != ROW || p == g_home) && k == (count[p] > hide[p] || s.place == ROW)) paint_pile(p, 0); }
    whole = 0; show(0, 0, W, H); SetCursor(c);
}
static void caption(void)
{
    char b[120], old[120], f[60]; u16 done = 0, s; u8 p; for (p = g_home; p < n_piles; p++) done += count[p] != 0;
    strcpy(f, text(T_CAPTION + level)); s = 500 + 100 * done; s = s > acts ? s - acts : 0; wsprintf(b, f, seed, s);
    GetWindowText(win, old, sizeof old); if (strcmp(b, old)) SetWindowText(win, b);
}
static int resize(int w, int h)
{
    HBITMAP b; if (w < 1 || h < 1) return 1; if (board) { SelectObject(bdc, none); DeleteObject(board); board = 0; }
    b = CreateCompatibleBitmap(wdc, w, h); if (!b) return 0; SelectObject(bdc, b); board = b; W = w; H = h; SelectObject(cdc, none); return 1;
}

/* ---- cards in the air ---- */
static int air_x, air_y, air_h; static u8 in_air;
static void lift(u8 p, u8 i, u8 n)              /* n cards from i on; they stay on the board */
{
    Spot s; u8 k; int y = 0, d; spot(p, &s); d = s.place == PLAIN ? s.up : 0;
    for (k = 0; k < n; k++) { if (y + CH > SPR_H) { y = SPR_H - CH; d = 0; } draw(sdc, 0, y, card[p][i + k], k + 1 == n || !d ? CH : d + 2, 0); if (k + 1 < n) y += d; }
    air_h = y + CH; where(p, i, &air_x, &air_y); in_air = 1;
}
static void lay(HDC dc, int x, int y)
{
    BitBlt(dc, x + 2, y, CW - 4, 1, sdc, 2, 0, SRCCOPY); BitBlt(dc, x + 1, y + 1, CW - 2, 1, sdc, 1, 1, SRCCOPY); BitBlt(dc, x, y + 2, CW, air_h - 4, sdc, 0, 2, SRCCOPY);
    BitBlt(dc, x + 1, y + air_h - 2, CW - 2, 1, sdc, 1, air_h - 2, SRCCOPY); BitBlt(dc, x + 2, y + air_h - 1, CW - 4, 1, sdc, 2, air_h - 1, SRCCOPY);
}
static void fly(int x, int y)                   /* from where they are to there, in one step */
{
    int l = min(x, air_x), t = min(y, air_y), r = max(x, air_x) + CW, b = max(y, air_y) + air_h;
    if (r - l > MIX_W || b - t > MIX_H) { show(air_x, air_y, air_x + CW, air_y + air_h); l = x; t = y; r = x + CW; b = y + air_h; }
    air_x = x; air_y = y; if (l < 0) l = 0; if (t < 0) t = 0; if (r > W) r = W; if (b > H) b = H; if (l >= r || t >= b) return;
    BitBlt(mdc, 0, 0, r - l, b - t, bdc, l, t, SRCCOPY); lay(mdc, x - l, y - t); BitBlt(wdc, l, t, r - l, b - t, mdc, 0, 0, SRCCOPY);
}
typedef DWORD (FAR PASCAL *Clock)(void); static Clock fine; static HINSTANCE mm;       /* thousandths of a second, if this Windows has MMSYSTEM */
static u32 now(void) { return fine ? fine() : GetTickCount(); }
static void pace(u32 *t, u16 ms) { if (fine) { while (now() - *t < ms) ; *t = now(); } }        /* without it, as fast as they go */
static void clock_on(void)
{
    OFSTRUCT o; u16 old = SetErrorMode(SEM_NOOPENFILEERRORBOX); if (OpenFile("MMSYSTEM.DLL", &o, OF_EXIST) != HFILE_ERROR) mm = LoadLibrary("MMSYSTEM.DLL"); SetErrorMode(old);
    if ((u16)mm < 32) mm = 0; else fine = (Clock)GetProcAddress(mm, "timeGetTime");
}
static void glide(int x, int y, u8 quick)       /* and on, until there */
{
    int x0 = air_x, y0 = air_y, dx = x - x0, dy = y - y0, n = (max(abs(dx), abs(dy)) / (quick ? 60 : 40)) + 2, k; u32 t = now();
    if (n > 10) n = 10; if (!animate) n = 1;
    for (k = 1; k <= n; k++) { fly(x0 + (int)((long)dx * k / n), y0 + (int)((long)dy * k / n)); if (k < n) pace(&t, 12); }
    in_air = 0;
}

/* ---- moves ---- */
static void unmark(void)
{
    u8 p; for (p = 0; p < n_piles; p++) if (mark[p] != NONE) { mark[p] = NONE; paint_pile(p, 1); } sel = NONE; if (hinted) { KillTimer(win, 1); hinted = 0; }
}
static void do_move(Move *m, u8 how, u8 flying) /* flying: they are in the air already */
{
    int x, y; u8 k; unmark(); hint_k = 0;
    if (!counted) { counted = 1; if (level) { char b[10]; wsprintf(b, "Played%d", level); put_ini(b, get_ini(b, 0) + 1); } else put_ini("Played0", get_ini("Played0", 0) + 1); }
    if (!(how & AUTO)) acts++;
    if (m->to == NONE) {
        apply(m, how); for (k = 0; k < 10; k++) hide[k] = 1; paint_pile(m->from, 1);
        for (k = 0; k < 10; k++) { lift(k, count[k] - 1, 1); where(m->from, count[m->from], &air_x, &air_y); where(k, count[k] - 1, &x, &y); glide(x, y, 1); hide[k] = 0; paint_pile(k, 1); }
        return;
    }
    if (!flying) lift(m->from, count[m->from] - m->n, m->n);
    apply(m, how); hide[m->from] = 0; hide[m->to] = m->n;
    paint_pile(m->from, 0); fly(air_x, air_y);  /* what they leave behind appears under them */
    { Spot s; spot(m->from, &s); show(s.x, s.y, s.x + CW, air_y); show(s.x, air_y + air_h, s.x + CW, H); if (air_x > s.x) show(s.x, 0, min(air_x, s.x + CW), H); if (air_x < s.x) show(max(air_x + CW, s.x), 0, s.x + CW, H); }
    where(m->to, count[m->to] - m->n, &x, &y); glide(x, y, how & AUTO); hide[m->to] = 0; paint_pile(m->to, 1);
}
static void stats(u8 won) { char b[10], c[10]; int n; wsprintf(b, "Won%d", level); wsprintf(c, "Row%d", level); if (won) put_ini(b, get_ini(b, 0) + 1); n = won ? get_ini(c, 0) + 1 : 0; put_ini(c, n); wsprintf(b, "Best%d", level); if (n > get_ini(b, 0)) put_ini(b, n); }
static void begin(u32 s, u8 l) { start(s, l); memset(mark, NONE, sizeof mark); memset(hide, 0, sizeof hide); sel = NONE; hint_k = 0; over = counted = 0; caption(); paint_all(); }
static u32 any(void) { static u32 r; r = (r ^ (u32)time(NULL)) * 1103515245ul + 12345 + now() * 7919; return 1 + (r >> 4) % 1000000ul; }
static u8 give_up(void) { if (!nmoves || over) return 1; if (say(T_GIVEUP, MB_YESNO | MB_ICONQUESTION) != IDYES) return 0; stats(0); return 1; }

static int stopped(void)                        /* a key or a button: enough */
{
    MSG m; while (PeekMessage(&m, NULL, 0, 0, PM_NOREMOVE)) {
        u16 k = m.message; if (k == WM_QUIT || k == WM_COMMAND || k == WM_SYSCOMMAND || k == WM_CLOSE || k == WM_NCLBUTTONDOWN || k == WM_SYSKEYDOWN) return 1;
        PeekMessage(&m, NULL, 0, 0, PM_REMOVE); if (k == WM_KEYDOWN || k == WM_LBUTTONDOWN || k == WM_RBUTTONDOWN) return 1; if (k != WM_CHAR && k != WM_KEYUP) DispatchMessage(&m);
    }
    return !IsWindow(win) || IsIconic(win);
}
static void party(void)                         /* the cards jump off the table */
{
    u8 r, p; int x, y, vx, vy; u32 t = now(); HDC dc = GetDC(win);
    for (r = 13; r--; ) for (p = g_home; p < n_piles; p++) {
        u8 c = card[p][0]; Spot s; c = SUIT(c) * 13 + r; spot(p, &s); x = s.x; y = min(s.y, H - CH) * 8; vx = rand() % 7 + 2; if (rand() % 3 && x > W / 4) vx = -vx; vy = -(rand() % 90 + (s.y > H / 2 ? 40 : 0));
        while (x > -CW && x < W) {
            draw(dc, x, y / 8, c, CH, 0); x += vx; y += vy; vy += 5; if (y > (H - CH) * 8) { y = (H - CH) * 8; vy = -(int)((long)vy * 27 / 32); if (vy > -12) vy = 0; }
            if (stopped()) goto end; pace(&t, 10);
        }
    }
end: if (IsWindow(win)) ReleaseDC(win, dc);
}
static void settle(void)                        /* after the player moved */
{
    Move m; while (g_auto(&m)) do_move(&m, AUTO, 0); caption();
    if (g_won()) { over = 1; stats(1); party(); if (!IsWindow(win)) return; paint_all(); if (say(T_WON, MB_YESNO | MB_ICONEXCLAMATION) == IDYES) begin(any(), level); }
    else if (!g_hint(0, &m)) say(T_STUCK, MB_OK | MB_ICONINFORMATION);
}
static void undo(void)
{
    Move m; int x, y; if (!nmoves || over) return; unmark(); hint_k = 0; acts++;
    do {
        if (moves[nmoves - 1].to == NONE) { take_back(&m); paint_all(); }
        else {
            m = moves[nmoves - 1]; lift(m.to, count[m.to] - m.n, m.n); take_back(&m); hide[m.from] = m.n; paint_pile(m.to, 0); fly(air_x, air_y); paint_pile(m.from, 0);
            where(m.from, count[m.from] - m.n, &x, &y); glide(x, y, 1); hide[m.from] = 0; paint_pile(m.to, 1); paint_pile(m.from, 1);
        }
    } while (m.how & AUTO);
    caption();
}
static void hint(void)
{
    Move m; u8 k; if (over) return; k = (u8)(sel != NONE); unmark(); if (k) hint_k = 0;
    if (!g_hint(hint_k, &m)) { hint_k = 0; if (!g_hint(0, &m)) return; }
    hint_k++; mark[m.from] = count[m.from] - m.n; paint_pile(m.from, 1); if (m.to != NONE) { mark[m.to] = count[m.to] ? count[m.to] - 1 : 0; paint_pile(m.to, 1); }
    hinted = 1; SetTimer(win, 1, 1500, NULL);
}
static void deal(void) { Move m; if (over || !count[10] || g_home != 11) return; m.from = 10; m.to = NONE; m.n = 10; if (!legal(&m)) { say(T_EMPTY, MB_OK | MB_ICONINFORMATION); return; } do_move(&m, 0, 0); settle(); }

/* ---- the mouse ---- */
static u8 held = NONE, held_i, dragging; static int grab_x, grab_y, down_x, down_y; static u8 peek;
static u8 hit(int x, int y, u8 *i)              /* the pile there, and the card */
{
    u8 p, empty = NONE; int cx, cy; Spot s;
    for (p = n_piles; p--; ) {
        spot(p, &s);
        if (s.place == PLAIN) { if (x < s.x || x >= s.x + CW || y < s.y) continue; for (*i = count[p]; (*i)--; ) { where(p, *i, &cx, &cy); if (y >= cy) { if (y < cy + CH) return p; break; } } if (!count[p] && y < s.y + CH) empty = p; }
        else { cx = s.x; if (s.place == STACK && count[p]) cx += (count[p] - 1) / 10 * s.dx; if (x >= cx && x < s.x + CW && y >= s.y && y < s.y + CH) { *i = count[p] ? count[p] - 1 : 0; return p; } }
    }
    *i = 0; return empty;                       /* its neighbour may cover a part of it */
}
static void drop_all(void)                      /* back to where they were */
{
    int x, y; if (held == NONE) return; ReleaseCapture();
    if (dragging) { where(held, held_i, &x, &y); glide(x, y, 1); hide[held] = 0; paint_pile(held, 1); }
    held = NONE; dragging = 0;
}
static void press(int x, int y)
{
    u8 p, i, was = sel, k; Move m; if (over) return; p = hit(x, y, &i);
    if (was != NONE) {
        m.from = was; m.to = p; k = p == NONE || p == was ? NONE : g_pick(was, sel_i, &m.to); unmark(); if (p == was) return;
        if (k != NONE) { m.n = count[was] - k; do_move(&m, 0, 0); settle(); return; }
    }
    if (p == NONE) return; if (hinted) unmark(); if (g_home == 11 && p == 10) { deal(); return; }
    if (p >= g_home || !count[p] || card[p][i] & DOWN) return;
    held = p; held_i = i; down_x = x; down_y = y; dragging = 0; SetCapture(win);
}
static void moved(int x, int y)
{
    if (held == NONE) return;
    if (!dragging) {
        if (abs(x - down_x) < 4 && abs(y - down_y) < 4) return; if (!g_lift(held, held_i)) return;
        lift(held, held_i, count[held] - held_i); grab_x = down_x - air_x; grab_y = down_y - air_y; hide[held] = count[held] - held_i; paint_pile(held, 0); dragging = 1;
    }
    fly(x - grab_x, y - grab_y);
}
static void release(void)
{
    u8 p, best = NONE, n; long a, most = 0; int x, y; Spot s; Move m; if (held == NONE) return;
    if (!dragging) {                            /* a click: chosen, or home at once if there is nothing else */
        p = held; held = NONE; ReleaseCapture(); while (held_i < count[p] && !g_lift(p, held_i)) held_i++; if (held_i >= count[p]) return;
        sel = p; sel_i = held_i; mark[p] = sel_i; paint_pile(p, 1); return;
    }
    for (p = 0; p < n_piles; p++) if (g_drop(held, held_i, p)) {        /* where they cover most */
        spot(p, &s); n = count[p]; if (s.place == ROW) continue; if (n) where(p, n - 1, &x, &y); else { x = s.x; y = s.y; }
        x = CW - abs(x - air_x); y = min(air_y + air_h, y + CH) - max(air_y, s.place == PLAIN ? s.y : y); if (x <= 0 || y <= 0) continue; a = (long)x * min(y, CH); if (a > most) { most = a; best = p; }
    }
    if (best == NONE) { drop_all(); return; }
    ReleaseCapture(); m.from = held; m.to = best; m.n = count[held] - held_i; held = NONE; dragging = 0; do_move(&m, 0, 1); settle();
}
static void twice(int x, int y) { u8 p, i; Move m; if (over) return; p = hit(x, y, &i); if (p == NONE) return; if (g_home == 11 && p == 10) { deal(); return; } unmark(); if (g_twice(p, i, &m)) { do_move(&m, 0, 0); settle(); } }

/* ---- the game that was left half way ---- */
static void save(void)
{
    HFILE f; u16 i; if (over || !nmoves || nmoves >= MOVES - 1) { OFSTRUCT o; OpenFile(saved, &o, OF_DELETE); return; }
    f = _lcreat(saved, 0); if (f == HFILE_ERROR) return;
    _lwrite(f, "CG1", 4); _lwrite(f, (char *)&seed, 4); _lwrite(f, (char *)&level, 1); _lwrite(f, (char *)&acts, 2); _lwrite(f, (char *)&nmoves, 2);
    i = nmoves * sizeof(Move); i = _lwrite(f, (char FAR *)moves, i) == i; _lclose(f); if (!i) { OFSTRUCT o; OpenFile(saved, &o, OF_DELETE); }
}
static u8 restore(void)
{
    HFILE f = _lopen(saved, READ); char id[4]; u32 s; u8 l, ok = 0; u16 a, n, i; if (f == HFILE_ERROR) return 0;
    if (_lread(f, id, 4) == 4 && !memcmp(id, "CG1", 4) && _lread(f, (char *)&s, 4) == 4 && _lread(f, (char *)&l, 1) == 1 && _lread(f, (char *)&a, 2) == 2 && _lread(f, (char *)&n, 2) == 2 && l <= 4 && l != 3 && (l != 0) == (g_home == 11) && n < MOVES) {
        start(s, l); ok = 1;
        for (i = 0; ok && i < n; i++) { Move m; if (_lread(f, (char *)&m, sizeof m) != sizeof m || !legal(&m)) ok = 0; else apply(&m, m.how & AUTO); }
        acts = a; counted = 1; if (g_won()) ok = 0;
    }
    _lclose(f); return ok;
}

/* ---- dialogs ---- */
static u32 asked;
BOOL FAR PASCAL __export plain(HWND w, UINT m, WPARAM p, LPARAM l)
{
    BOOL ok; (void)l;
    if (m == WM_INITDIALOG) { char b[12]; if (GetDlgItem(w, ID_NUMBER)) { wsprintf(b, "%lu", seed); SetDlgItemText(w, ID_NUMBER, b); SendDlgItemMessage(w, ID_NUMBER, EM_LIMITTEXT, 7, 0); } return TRUE; }
    if (m == WM_COMMAND && p == IDOK && GetDlgItem(w, ID_NUMBER)) {
        char b[12]; u8 i; GetDlgItemText(w, ID_NUMBER, b, sizeof b); asked = 0; ok = b[0] != 0; for (i = 0; b[i]; i++) if (b[i] < '0' || b[i] > '9') ok = 0; else asked = asked * 10 + (b[i] - '0');
        if (!ok || !asked || asked > 1000000ul) { MessageBeep(0); SetFocus(GetDlgItem(w, ID_NUMBER)); SendDlgItemMessage(w, ID_NUMBER, EM_SETSEL, 0, 0xFFFF0000ul); return TRUE; }
    }
    if (m == WM_COMMAND && (p == IDOK || p == IDCANCEL)) { EndDialog(w, p); return TRUE; }
    return FALSE;
}
BOOL FAR PASCAL __export backs(HWND w, UINT m, WPARAM p, LPARAM l)      /* the twelve backs; a click takes one */
{
    PAINTSTRUCT ps; u8 i; int x, y; RECT r, c; u8 was = back;
    switch (m) {
    case WM_INITDIALOG: GetWindowRect(w, &r); GetClientRect(w, &c); x = 6 * (CW + 8) + 8 + (r.right - r.left) - c.right; y = 2 * (CH + 8) + 8 + (r.bottom - r.top) - c.bottom;
        SetWindowPos(w, NULL, max(0, (GetSystemMetrics(SM_CXSCREEN) - x) / 2), max(0, (GetSystemMetrics(SM_CYSCREEN) - y) / 2), x, y, SWP_NOZORDER); return TRUE;
    case WM_PAINT: BeginPaint(w, &ps);
        for (i = 0; i < BACKS; i++) { x = 8 + i % 6 * (CW + 8); y = 8 + i / 6 * (CH + 8); if (i == was) { r.left = x - 4; r.top = y - 4; r.right = x + CW + 4; r.bottom = y + CH + 4; FillRect(ps.hdc, &r, GetStockObject(BLACK_BRUSH)); } back = i; draw(ps.hdc, x, y, DOWN, CH, 0); }
        back = was; EndPaint(w, &ps); return TRUE;
    case WM_LBUTTONDOWN: x = (int)LOWORD(l) - 8; y = (int)HIWORD(l) - 8; if (x >= 0 && y >= 0 && x % (CW + 8) < CW && y % (CH + 8) < CH && x / (CW + 8) < 6 && y / (CH + 8) < 2) EndDialog(w, 10 + x / (CW + 8) + y / (CH + 8) * 6); return TRUE;
    case WM_COMMAND: if (p == IDCANCEL) EndDialog(w, 0); return TRUE;
    }
    return FALSE;
}
static int dialog(int id, DLGPROC f) { FARPROC p = MakeProcInstance((FARPROC)f, inst); int r = DialogBox(inst, MAKEINTRESOURCE(lang + id), win, (DLGPROC)p); FreeProcInstance(p); UpdateWindow(win); return r; }

static void checks(void)
{
    u8 l; CheckMenuItem(menu, M_ANIMATE, animate ? MF_CHECKED : MF_UNCHECKED); for (l = 1; l < 5; l++) CheckMenuItem(menu, M_LEVEL + l, l == level ? MF_CHECKED : MF_UNCHECKED);
}
static void command(int id)
{
    char b[200], k[10]; int r;
    if (held != NONE) drop_all();
    switch (id) {
    case M_NEW: if (give_up()) begin(any(), level); break;
    case M_CHOOSE: if (dialog(D_CHOOSE, plain) == IDOK && give_up()) begin(asked, level); break;
    case M_AGAIN: if (nmoves || over) { r = counted && !over; begin(seed, level); counted = (u8)r; } break;
    case M_UNDO: undo(); break;
    case M_HINT: hint(); break;
    case M_DEAL: unmark(); deal(); break;
    case M_ESCAPE: unmark(); break;
    case M_LEVEL + 1: case M_LEVEL + 2: case M_LEVEL + 4: if (id - M_LEVEL != level && give_up()) { begin(any(), (u8)(id - M_LEVEL)); put_ini("Suits", level); checks(); } break;
    case M_BACK: if (g_home == 11 && (r = dialog(D_BACK, backs)) >= 10) { back = (u8)(r - 10); put_ini("Back", back); paint_all(); } break;
    case M_ANIMATE: animate = !animate; put_ini("Animate", animate); checks(); break;
    case M_STATS: { int a[4]; static char *n[4] = { "Played", "Won", "Row", "Best" }; for (r = 0; r < 4; r++) { wsprintf(k, "%s%d", (LPSTR)n[r], level); a[r] = get_ini(k, 0); } wsprintf(b, text(T_STATS), a[0], a[1], a[2], a[3]); MessageBox(win, b, text(T_NAME), MB_OK); break; }
    case M_LANGUAGE: { HMENU o = menu; lang = lang == ENGLISH ? SPANISH : ENGLISH; WritePrivateProfileString(name, "Language", lang == SPANISH ? "es" : "en", ini); menu = LoadMenu(inst, MAKEINTRESOURCE(lang)); SetMenu(win, menu); DestroyMenu(o); checks(); caption(); break; }
    case M_HOW: dialog(D_HOW, plain); break;
    case M_ABOUT: dialog(D_ABOUT, plain); break;
    case M_EXIT: SendMessage(win, WM_CLOSE, 0, 0); break;
    }
}
LRESULT FAR PASCAL __export wndproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; u8 i, k; int x, y;
    switch (m) {
    case WM_COMMAND: command(p); return 0;
    case WM_LBUTTONDOWN: press((int)LOWORD(l), (int)HIWORD(l)); return 0;
    case WM_LBUTTONDBLCLK: twice((int)LOWORD(l), (int)HIWORD(l)); return 0;
    case WM_MOUSEMOVE: if (held != NONE) { if (GetCapture() == w) moved((int)LOWORD(l), (int)HIWORD(l)); else drop_all(); } return 0;
    case WM_LBUTTONUP: release(); return 0;
    case WM_RBUTTONDOWN:                        /* a card that others cover, whole */
        if (held != NONE || over) return 0; k = hit((int)LOWORD(l), (int)HIWORD(l), &i); if (k == NONE || k >= n_cols || i >= count[k] || card[k][i] & DOWN) return 0;
        where(k, i, &x, &y); draw(wdc, x, y, card[k][i], CH, 0); peek = 1; SetCapture(w); return 0;
    case WM_RBUTTONUP: if (peek) { peek = 0; ReleaseCapture(); show(0, 0, W, H); } return 0;
    case WM_CANCELMODE: drop_all(); if (peek) { peek = 0; show(0, 0, W, H); } break;
    case WM_TIMER: if (hinted) unmark(); return 0;
    case WM_SIZE: if (p != SIZE_MINIMIZED && wdc) { drop_all(); if (!resize(LOWORD(l), HIWORD(l))) { say(T_MEMORY, MB_OK | MB_ICONSTOP); DestroyWindow(w); return 0; } paint_all(); } return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO FAR *)l)->ptMinTrackSize.x = min(n_cols * (CW + 2) + 12, 640); ((MINMAXINFO FAR *)l)->ptMinTrackSize.y = 420; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &ps); if (board) { BitBlt(ps.hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top, bdc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY); if (dragging) fly(air_x, air_y); } EndPaint(w, &ps); return 0;
    case WM_ENDSESSION: if (p) save(); return 0;
    case WM_CLOSE: save(); DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, m, p, l);
}
int PASCAL WinMain(HINSTANCE h, HINSTANCE before, LPSTR line, int how)
{
    WNDCLASS c; MSG m; HACCEL accel; char b[8]; u16 n; int x, y; HGLOBAL g; u8 l; (void)line;
    inst = h; LoadString(h, ENGLISH + T_NAME, name, sizeof name); wsprintf(ini, "%s.INI", (LPSTR)name); AnsiUpper(ini);
    if (before) { win = FindWindow(name, NULL); if (win) { if (IsIconic(win)) ShowWindow(win, SW_RESTORE); BringWindowToTop(win); } return 0; }
    GetPrivateProfileString(name, "Language", "en", b, 8, ini); if (!lstrcmpi(b, "es")) lang = SPANISH;
    animate = get_ini("Animate", 1) != 0; back = (u8)get_ini("Back", 0); if (back >= BACKS) back = 0;
    l = g_home == 11 ? (u8)get_ini("Suits", 1) : 0; if (l == 3 || l > 4 || (!l && g_home == 11)) l = 1;
    n = GetModuleFileName(h, saved, 140); strcpy(saved + n - 3, "SAV");
    clock_on(); if (!pics_open(h)) { say(T_NOCARDS, MB_OK | MB_ICONSTOP); return 1; }
    g = GlobalAlloc(GMEM_MOVEABLE, (u32)MOVES * sizeof(Move)); if (!g) { say(T_MEMORY, MB_OK | MB_ICONSTOP); return 1; } moves = (Move FAR *)GlobalLock(g);
    green = CreateSolidBrush(GREEN); dark = CreatePen(PS_SOLID, 1, RGB(0, 0, 0)); lit = CreatePen(PS_SOLID, 1, RGB(255, 255, 0));
    memset(&c, 0, sizeof c); c.style = CS_OWNDC | CS_DBLCLKS; c.hInstance = h; c.hIcon = LoadIcon(h, MAKEINTRESOURCE(1)); c.lpfnWndProc = wndproc; c.lpszClassName = name; c.hCursor = LoadCursor(NULL, IDC_ARROW); if (!RegisterClass(&c)) return 1;
    menu = LoadMenu(h, MAKEINTRESOURCE(lang)); accel = LoadAccelerators(h, MAKEINTRESOURCE(1));
    x = min(n_cols * (CW + 8) + 24, GetSystemMetrics(SM_CXSCREEN)); y = min(560, GetSystemMetrics(SM_CYSCREEN));
    win = CreateWindow(name, name, WS_OVERLAPPEDWINDOW, (GetSystemMetrics(SM_CXSCREEN) - x) / 2, 0, x, y, NULL, menu, h, NULL); if (!win) return 1;
    memset(mark, NONE, sizeof mark); srand((u16)now());
    if (!restore()) start(any(), l), counted = 0; checks();
    wdc = GetDC(win); bdc = CreateCompatibleDC(wdc); cdc = CreateCompatibleDC(wdc); sdc = CreateCompatibleDC(wdc); mdc = CreateCompatibleDC(wdc);
    spr = CreateCompatibleBitmap(wdc, CW, SPR_H); mix = CreateCompatibleBitmap(wdc, MIX_W, MIX_H);
    if (!bdc || !cdc || !sdc || !mdc || !spr || !mix) { say(T_MEMORY, MB_OK | MB_ICONSTOP); return 1; }
    none = SelectObject(sdc, spr); SelectObject(mdc, mix); caption();
    ShowWindow(win, how == SW_SHOWNORMAL && GetSystemMetrics(SM_CXSCREEN) <= 640 ? SW_SHOWMAXIMIZED : how);
    if (!board && !IsIconic(win) && IsWindow(win)) { RECT r; GetClientRect(win, &r); if (!resize(r.right, r.bottom)) return 1; paint_all(); }
    UpdateWindow(win);
    while (GetMessage(&m, NULL, 0, 0)) if (!TranslateAccelerator(win, accel, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
    SelectObject(bdc, none); SelectObject(cdc, none); SelectObject(sdc, none); SelectObject(mdc, none); DeleteDC(bdc); DeleteDC(cdc); DeleteDC(sdc); DeleteDC(mdc);
    if (board) DeleteObject(board); DeleteObject(spr); DeleteObject(mix); DeleteObject(green); DeleteObject(dark); DeleteObject(lit); pics_close(); if (mm) FreeLibrary(mm);
    return m.wParam;
}
