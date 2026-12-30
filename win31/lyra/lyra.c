/* lyra.c - the window, the list and the sound card
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"
#include <mmsystem.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dos.h>
#include <direct.h>
#undef NULL
#define NULL 0
#include "adlib.h"
#include "lyra.h"

static HINSTANCE inst; static HWND win, list; static HMENU menu; static HFONT bold, plain;
static int lang = ENGLISH;
static char *text(int id) { static char b[200]; b[0] = 0; LoadString(inst, lang + id, b, sizeof b); return b; }
static void copy(char FAR *to, char FAR *from, int most) { while (--most && *from) *to++ = *from++; *to = 0; }    /* lstrcpyn: early versions of Windows 3.1 do not have it */

/* ---- memory of the song, and its file ---- */
#define MAX_HELD 700
static HGLOBAL held[MAX_HELD]; static u16 nheld;
void FAR *getmem(u32 size)
{
    HGLOBAL h; void FAR *p;
    if (nheld == MAX_HELD || GetFreeSpace(0) < size + 200000ul) return NULL;       /* some for the rest of Windows */
    h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size ? size : 1); if (!h) return NULL;
    p = GlobalLock(h); if (!p) { GlobalFree(h); return NULL; }
    held[nheld++] = h; return p;
}
static u8 fixed;                                /* what is read in the interrupt must not move */
static void give_all(void) { while (nheld) { HGLOBAL h = held[--nheld]; if (fixed) GlobalUnfix(h); GlobalUnlock(h); GlobalFree(h); } fixed = 0; }

static HFILE file = HFILE_ERROR; static u32 file_at; u32 in_size;
u16 in_read(u32 pos, void *buf, u16 n)
{
    u16 k = 0;
    if (pos < in_size) {
        if (pos != file_at) _llseek(file, pos, 0);
        k = _lread(file, buf, n); if (k == (u16)HFILE_ERROR) k = 0;
        file_at = pos + k;
    }
    if (k < n) memset((u8 *)buf + k, 0, n - k);
    return k;
}

/* ---- the list ---- */
#define MAX_LIST 500
#define PATH 80
static char FAR *paths; static u16 FAR *order; static u16 nlist, cur;           /* cur: a place in order */
static u8 repeat, shuffle;
#define PATH_OF(i) (paths + (u16)(i) * PATH)
static char FAR *last_part(char FAR *p) { char FAR *q; for (q = p; *p; p++) if (*p == '\\' || *p == ':' || *p == '/') q = p + 1; return q; }

/* ---- the sound ---- */
enum { STOPPED, PLAYING, PAUSED };
#define BUF 2048                                /* 93 ms at 22050 Hz */
#define NBUF 40
typedef struct { WAVEHDR h; u8 out[BUF], in[BUF]; } Buf;        /* in: as it was before the volume */
static Buf FAR *buf[NBUF]; static u8 bar_buf[NBUF][2][BARS];
static HWAVEOUT dev; static u16 dev_rate; static u8 dev_open, is_adlib;
static u8 state, loaded, finished, tries; static int error;     /* error: number of a text */
static u8 head, tail, queued, late; static u32 from_ms, played, mark, stopped_at;
static u8 volume = 16; u8 loud[256]; static u8 shown[BARS], bar[BARS], voice_level[9], voice_hits[9];
static u16 nerrors, wait_error;
static void next_song(int by, int by_itself);

static void set_loud(void)
{
    static const u16 gain[21] = { 0, 3, 4, 5, 6, 8, 10, 13, 16, 20, 26, 32, 41, 51, 64, 81, 102, 128, 162, 203, 256 };      /* 2 dB each */
    u16 i; for (i = 0; i < 256; i++) loud[i] = (u8)(128 + (IMUL((i16)i - 128, gain[volume]) + 128 >> 8));
    if (is_adlib) ad_volume(volume ? (u8)((20 - volume) * 8 / 3) : 63);
}

static void dev_close(void)
{
    u8 i; if (!dev_open) return;
    waveOutReset(dev); for (i = 0; i < NBUF; i++) waveOutUnprepareHeader(dev, &buf[i]->h, sizeof(WAVEHDR));
    waveOutClose(dev); dev_open = 0; queued = 0;
}

static int dev_get(u16 rate)                    /* 0, or an error of Windows */
{
    PCMWAVEFORMAT p; u8 i; int e;
    if (dev_open && dev_rate == rate) return 0;
    dev_close(); if (!waveOutGetNumDevs()) return MMSYSERR_NODRIVER;
    for (i = 0; i < NBUF; i++) if (!buf[i]) {
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE | GMEM_ZEROINIT, sizeof(Buf)); if (!h) return MMSYSERR_NOMEM;
        buf[i] = (Buf FAR *)GlobalLock(h);
    }
    memset(&p, 0, sizeof p); p.wf.wFormatTag = WAVE_FORMAT_PCM; p.wf.nChannels = 1; p.wf.nSamplesPerSec = p.wf.nAvgBytesPerSec = rate; p.wf.nBlockAlign = 1; p.wBitsPerSample = 8;
    e = waveOutOpen(&dev, (UINT)WAVE_MAPPER, (LPWAVEFORMAT)&p, (DWORD)(UINT)win, 0, CALLBACK_WINDOW); if (e) return e;
    dev_open = 1; dev_rate = rate;
    for (i = 0; i < NBUF; i++) {
        fmemset(&buf[i]->h, 0, sizeof(WAVEHDR)); buf[i]->h.lpData = (LPSTR)buf[i]->out; buf[i]->h.dwBufferLength = BUF;
        if ((e = waveOutPrepareHeader(dev, &buf[i]->h, sizeof(WAVEHDR))) != 0) { dev_close(); return e; }
    }
    head = tail = queued = 0; return 0;
}

static u32 buf_ms(u32 n) { return n / dev_rate * (BUF * 1000ul) + n % dev_rate * (BUF * 1000ul) / dev_rate; }
static u32 since(void) { u32 t = (state == PLAYING ? timeGetTime() : stopped_at) - mark, m = buf_ms(1); return queued ? t < m ? t : m : 0; }

static u32 position(void)
{
    u32 a, b;
    if (!loaded || state == STOPPED) return 0;
    if (song.kind == K_OPL) { do { a = ad_now; b = ad_now; } while (a != b); }  /* the interrupt may come in the middle */
    else a = from_ms + (dev_open ? buf_ms(played) + since() : 0);
    return a > song.ms ? song.ms : a;
}

static void empty_queue(u32 ms) { if (dev_open) waveOutReset(dev); head = tail = queued = 0; played = 0; from_ms = ms; finished = 0; mark = stopped_at = timeGetTime(); }

/* Not waveOutPause: the driver of the Sound Blaster waits for its interrupt, and if it has not stopped in two seconds
   it does not work again until Windows is started.  What is in the queue is kept, and sent again from the same place. */
static void wave_pause(void) { stopped_at = timeGetTime(); state = PAUSED; waveOutReset(dev); }
static void wave_go_on(void)
{
    u8 i = tail, k; u32 t = since(); u16 skip;
    t = t > 85 ? t - 85 : 0; skip = (u16)(t * dev_rate / 1000) & ~1;            /* the driver says that a piece is over when it has read it, a little before it is heard */
    if (skip > BUF - 2) skip = BUF - 2;
    for (k = 0; k < queued; k++) {
        WAVEHDR FAR *h = &buf[i]->h; h->dwFlags &= ~(DWORD)WHDR_DONE; h->lpData = (LPSTR)buf[i]->out + skip; h->dwBufferLength = BUF - skip; skip = 0;
        if (waveOutWrite(dev, h, sizeof(WAVEHDR))) { h->dwFlags |= WHDR_DONE; break; }
        i = i == NBUF - 1 ? 0 : i + 1;
    }
    mark = timeGetTime() - t; state = PLAYING;
}

static void sound_off(void) { if (is_adlib) ad_pause(); if (dev_open) empty_queue(0); }

static void close_song(void)
{
    sound_off(); loaded = 0; song.kind = K_NONE; give_all();
    if (file != HFILE_ERROR) { _lclose(file); file = HFILE_ERROR; }
}

static void repaint(void) { RECT r; GetClientRect(win, &r); r.bottom = 142; InvalidateRect(win, &r, FALSE); }

static void line_of(u16 i)                      /* the line of the list window */
{
    char b[100]; int top = (int)SendMessage(list, LB_GETTOPINDEX, 0, 0), sel = (int)SendMessage(list, LB_GETCURSEL, 0, 0); u8 now = nlist && loaded && order[cur] == i;
    wsprintf(b, "%s%s", (LPSTR)(now ? "\273 " : "   "), last_part(PATH_OF(i)));
    if (now && song.name[0]) { lstrcat(b, "  -  "); strcat(b, song.name); }
    SendMessage(list, WM_SETREDRAW, FALSE, 0);
    SendMessage(list, LB_DELETESTRING, i, 0); SendMessage(list, LB_INSERTSTRING, i, (LPARAM)(LPSTR)b);
    SendMessage(list, LB_SETTOPINDEX, top, 0); if (sel >= 0) SendMessage(list, LB_SETCURSEL, sel, 0);
    SendMessage(list, WM_SETREDRAW, TRUE, 0); InvalidateRect(list, NULL, TRUE);
}

static void caption(void)
{
    char b[120];
    if (!loaded) { SetWindowText(win, "Lyra"); return; }
    wsprintf(b, "%s - Lyra", song.name[0] ? (LPSTR)song.name : (LPSTR)last_part(PATH_OF(order[cur]))); SetWindowText(win, b);
}

static int load(void)                           /* the song at cur */
{
    char ext[5], FAR *p; HCURSOR old; u16 i; int e;
    close_song(); error = 0;
    p = last_part(PATH_OF(order[cur])); while (*p && *p != '.') p++;
    copy(ext, *p ? p + 1 : p, 5);
    { char b[PATH]; copy(b, PATH_OF(order[cur]), PATH); file = _lopen(b, OF_READ | OF_SHARE_DENY_WRITE); }
    if (file == HFILE_ERROR) { error = T_ERROR + E_OPEN; return error; }
    old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    in_size = _llseek(file, 0, 2); file_at = in_size;
    e = song_open(ext); SetCursor(old);
    if (!e && song.kind == K_OPL) {
        for (i = 0; i < nheld; i++) GlobalFix(held[i]);
        fixed = 1;
        dev_close();                            /* others may want it */
        if (!is_adlib) { is_adlib = (u8)ad_open(); set_loud(); }
        if (!is_adlib) { close_song(); error = T_NOADLIB; return error; }
    } else if (is_adlib) { ad_close(); is_adlib = 0; }
    if (e) { close_song(); error = T_ERROR + e; return error; }
    loaded = 1; return 0;
}

static void start(u32 ms)                       /* plays the song from there */
{
    int e; HCURSOR old;
    if (!loaded) return;
    if (song.kind == K_WAVE) {
        e = dev_get(song.rate);
        if (e == WAVERR_BADFORMAT && want_rate > 11025) { want_rate = 11025; e = load(); if (e) return; e = dev_get(song.rate); }
        if (e == MMSYSERR_ALLOCATED && tries < 12) { state = PAUSED; from_ms = ms; tries++; return; }       /* the sound of Windows' start, perhaps: again soon */
        if (e) { error = e == MMSYSERR_ALLOCATED ? T_BUSY : e == MMSYSERR_NOMEM ? T_ERROR + E_MEMORY : T_NOWAVE; state = STOPPED; close_song(); repaint(); return; }
        old = SetCursor(LoadCursor(NULL, IDC_WAIT)); empty_queue(ms); pcm_seek(ms); SetCursor(old); mark = timeGetTime(); late = 0;
    } else { ad_seek(ms); ad_play(); }
    tries = 0; state = PLAYING;
}

static void play_cur(void)
{
    u16 old = 0xFFFF, i; static u16 before = 0xFFFF;
    if (!nlist) return;
    want_rate = 22050; tries = 0; old = before; wait_error = 0; load(); before = order[cur];
    if (old < nlist && old != before) line_of(old);
    line_of(before); SendMessage(list, LB_SETCURSEL, before, 0); SendMessage(list, LB_SETCARETINDEX, before, 0);
    memset(voice_hits, 0, 9); memset(voice_level, 0, 9); for (i = 0; i < 9; i++) voice_hits[i] = ad_hits[i];
    if (loaded) start(0); else state = STOPPED;
    if (!error) nerrors = 0; else if (++nerrors < nlist) wait_error = 30;       /* on with the next one, but let it be read */
    caption(); repaint();
}

static void stop(void)
{
    sound_off(); state = STOPPED; dev_close(); wait_error = 0; tries = 0;
    if (is_adlib) { ad_close(); is_adlib = 0; }
    repaint();
}

static void play_pause(void)
{
    if (state == PLAYING) {
        if (song.kind == K_OPL) { ad_pause(); state = PAUSED; } else wave_pause();
    } else if (state == PAUSED && !tries) {
        if (song.kind == K_OPL) { ad_play(); state = PLAYING; } else wave_go_on();
    } else if (state == STOPPED && loaded) {
        if (song.kind == K_OPL && !is_adlib) { is_adlib = (u8)ad_open(); set_loud(); if (!is_adlib) error = T_NOADLIB; }
        if (!error) start(0);
    } else if (state == STOPPED) play_cur();
    repaint();
}

static void seek(u32 ms)
{
    u8 was = state;
    if (!loaded || state == STOPPED || tries) return;
    if (ms >= song.ms) ms = song.ms > 500 ? song.ms - 500 : 0;
    if (song.kind == K_OPL) { ad_seek(ms); if (was == PLAYING) ad_play(); }
    else { HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT)); empty_queue(ms); pcm_seek(ms); SetCursor(old); }
    mark = stopped_at = timeGetTime();
}

static void next_song(int by, int by_itself)
{
    int n = (int)cur + by;
    if (!nlist) return;
    if (n < 0) n = repeat ? nlist - 1 : 0;
    if (n >= (int)nlist) { if (!repeat && by_itself) { stop(); cur = 0; loaded = 0; close_song(); line_of(order[nlist - 1]); caption(); repaint(); return; } n = 0; }
    { u16 was = order[cur]; loaded = 0; line_of(was); cur = (u16)n; }
    play_cur();
}

static int pump(void)                           /* one piece of sound; 0 if there is nothing to do */
{
    static u8 inside; Buf FAR *b; u16 k; int did = 0;
    if (inside || state != PLAYING) return 0;
    inside = 1;
    if (song.kind == K_OPL) { if (ad_end) { inside = 0; next_song(1, 1); return 1; } inside = 0; return 0; }
    while (queued && buf[tail]->h.dwFlags & WHDR_DONE) {
        tail = tail == NBUF - 1 ? 0 : tail + 1; queued--; played++; mark = timeGetTime();
        if (!queued && !finished && ++late == 4 && want_rate > 11025) {         /* this computer cannot do it: with half of the samples */
            u32 ms = position(); want_rate = 11025; inside = 0; if (!load()) start(ms); else state = STOPPED;
            return 1;
        }
    }
    if (!finished && queued < NBUF) {
        b = buf[head]; k = pcm_fill(b->in, BUF); did = 1;
        if (k < BUF) { finished = 1; fmemset(b->in + k, 128, BUF - k); }
        if (k) {
            bars_of(b->in, bar_buf[head][0]); bars_of(b->in + BAR_LEN, bar_buf[head][1]);
            h_loud(b->in, b->out, BUF); b->h.dwFlags &= ~(DWORD)WHDR_DONE; b->h.lpData = (LPSTR)b->out; b->h.dwBufferLength = BUF;
            if (!waveOutWrite(dev, &b->h, sizeof(WAVEHDR))) { if (!queued) mark = timeGetTime(); head = head == NBUF - 1 ? 0 : head + 1; queued++; } else finished = 1;
        }
    }
    inside = 0;
    if (finished && !queued) { next_song(1, 1); did = 1; }
    return did;
}

static void set_volume(int v)
{
    u8 i, k; if (v < 0) v = 0; if (v > 20) v = 20; if (v == volume) return;
    volume = (u8)v; set_loud();
    for (i = tail, k = 0; k < queued; k++) { h_loud(buf[i]->in, buf[i]->out, BUF); i = i == NBUF - 1 ? 0 : i + 1; }
}

/* ---- the list, again ---- */
static void new_order(u16 first)                /* the song first is at cur */
{
    u16 i, j, t;
    for (i = 0; i < nlist; i++) order[i] = i;
    if (!shuffle) { cur = first; return; }
    for (i = nlist; i > 1; i--) { j = (u16)(((u32)(u16)rand() * i) >> 15); t = order[i - 1]; order[i - 1] = order[j]; order[j] = t; }
    for (i = 0; i < nlist && order[i] != first; i++) ;
    if (i < nlist) { t = order[0]; order[0] = order[i]; order[i] = t; }
    cur = 0;
}

static u8 is_music(char FAR *n)
{
    static const char e[] = "MOD S3M WAV MID RMI IMF WLF CMF DRO VGM MUS "; const char *p; char FAR *d;
    for (d = n; *d && *d != '.'; d++) ;
    if (*d) for (p = e; *p; p += 4) if (d[1] == p[0] && d[2] == p[1] && d[3] == p[2] && !d[4]) return 1;
    return 0;
}

static int before(char FAR *a, char FAR *b)     /* names as people sort them: TRACK2 before TRACK10 */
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

static void whole_path(char *to, char FAR *from, char *base)            /* 80 bytes; base: a directory with \ at the end, or NULL for the current one */
{
    char b[PATH], d[PATH]; int n;
    copy(b, from, PATH); AnsiUpper(b); for (n = 0; b[n]; n++) if (b[n] == '/') b[n] = '\\';
    if (b[0] && b[1] == ':' && b[2] == '\\') { strcpy(to, b); return; }
    if (b[0] && b[1] == ':') { if (!_getdcwd(b[0] - 'A' + 1, d, 66)) strcpy(d, "C:\\"); memmove(b, b + 2, strlen(b) - 1); }
    else if (base) strcpy(d, base); else getcwd(d, 66);
    n = strlen(d); if (n && d[n - 1] != '\\') strcat(d, "\\");
    if (b[0] == '\\') d[2] = 0;
    if (strlen(d) + strlen(b) >= PATH) b[0] = 0;
    strcpy(to, d); strcat(to, b);
}

static int add(char FAR *path)                  /* one song; its place, or -1 */
{
    if (nlist == MAX_LIST) return -1;
    lstrcpy(PATH_OF(nlist), path); return nlist++;
}

static void add_dir(char *dir)                  /* with \ at the end: all the music there, in order */
{
    struct find_t f; char b[PATH], t[PATH]; u16 i, j, gap, first = nlist, n;
    if (strlen(dir) > PATH - 14) return;
    strcpy(b, dir); strcat(b, "*.*");
    if (!_dos_findfirst(b, _A_RDONLY, &f)) do { strupr(f.name); if (is_music(f.name)) { strcpy(b, dir); strcat(b, f.name); add(b); } } while (!_dos_findnext(&f));
    n = nlist - first;
    for (gap = n / 2; gap; gap /= 2) for (i = gap; i < n; i++) {
        lstrcpy(t, PATH_OF(first + i));
        for (j = i; j >= gap && before(PATH_OF(first + j - gap), t) > 0; j -= gap) fmemcpy(PATH_OF(first + j), PATH_OF(first + j - gap), PATH);
        lstrcpy(PATH_OF(first + j), t);
    }
}

static void add_list(char *name)                /* an M3U */
{
    HFILE f = _lopen(name, OF_READ); char line[PATH + 1], dir[PATH], b[PATH]; u16 n = 0, i, k; char *q;
    if (f == HFILE_ERROR) return;
    strcpy(dir, name); for (q = dir + strlen(dir); q > dir && q[-1] != '\\'; q--) ; *q = 0;
    for (;;) {
        k = _lread(f, in_buf, IN_BUF); if (k == (u16)HFILE_ERROR) k = 0;
        for (i = 0; i <= k; i++) {
            char c = i < k ? (char)in_buf[i] : k ? 0 : '\n';
            if (i == k && k) break;
            if (c == '\r' || c == '\n') { while (n && line[n - 1] == ' ') n--; line[n] = 0; if (n && line[0] != '#' && n < PATH) { whole_path(b, line, dir); add(b); } n = 0; }
            else if (n < PATH) line[n++] = c;
        }
        if (!k) break;
    }
    _lclose(f);
}

static int is_list(char *p) { int n = strlen(p); return n > 4 && !strcmp(p + n - 4, ".M3U"); }

static void fill_list(void)
{
    u16 i; char b[100];
    SendMessage(list, WM_SETREDRAW, FALSE, 0); SendMessage(list, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < nlist; i++) { wsprintf(b, "   %s", last_part(PATH_OF(i))); SendMessage(list, LB_ADDSTRING, 0, (LPARAM)(LPSTR)b); }
    SendMessage(list, WM_SETREDRAW, TRUE, 0); InvalidateRect(list, NULL, TRUE);
}

static void clear(void) { stop(); close_song(); nlist = cur = 0; error = 0; nerrors = 0; state = STOPPED; }

/* a file with the rest of its directory, a directory or a list */
static void open_path(char FAR *path)
{
    char b[PATH], want[PATH], line[PATH]; struct find_t f; char *p, *q; u16 i, first = 0;
    copy(line, path, PATH); for (p = line; *p == ' ' || *p == '"'; p++) ;
    for (q = p + strlen(p); q > p && (q[-1] == ' ' || q[-1] == '"'); ) *--q = 0;
    if (!*p) return;
    whole_path(b, p, NULL); clear(); strcpy(want, b);
    q = b + strlen(b);
    if (q[-1] == '\\' || (!_dos_findfirst(b, _A_SUBDIR | _A_RDONLY, &f) && f.attrib & _A_SUBDIR)) { if (q[-1] != '\\') strcat(b, "\\"); add_dir(b); }
    else if (is_list(b)) add_list(b);
    else {
        for (; q > b && q[-1] != '\\'; q--) ;
        *q = 0; add_dir(b);
        for (i = 0; i < nlist && lstrcmp(PATH_OF(i), want); i++) ;
        if (i == nlist) { if (nlist == MAX_LIST) nlist--; i = nlist; add(want); }       /* another extension, or it is not there: say so */
        first = i;
    }
    fill_list(); new_order(first);
    if (nlist) play_cur(); else { caption(); repaint(); }
}

static void several(char FAR *names, u8 more)   /* the answer of the dialog: a name, or a directory and names after it; more: add them */
{
    char dir[PATH], b[PATH], one[PATH]; u16 n, was; char FAR *p = names; u8 count = 0;
    for (n = 0; *p && *p != ' ' && n < PATH - 1; ) one[n++] = *p++;
    one[n] = 0; was = more ? nlist : 0;
    if (!*p && !more) { open_path(one); return; }
    if (!more) clear();
    whole_path(b, one, NULL);
    if (!*p) { if (is_list(b)) add_list(b); else add(b); }
    strcpy(dir, b); if (dir[strlen(dir) - 1] != '\\') strcat(dir, "\\");
    while (*p) {
        while (*p == ' ') p++;
        for (n = 0; *p && *p != ' ' && n < PATH - 1; ) one[n++] = *p++;
        one[n] = 0; if (!n) break;
        whole_path(b, one, dir); if (is_list(b)) add_list(b); else add(b);
        count++;
    }
    if (nlist == was) return;
    { u16 now = more && was ? order[cur] : 0; fill_list(); new_order(now); }
    if (!was || !more) play_cur(); else { SendMessage(list, LB_SETCURSEL, order[cur], 0); if (loaded) line_of(order[cur]); else repaint(); }
}

static void ask(u8 more)
{
    static char FAR *names; static char filter[160]; static char dir[PATH]; OPENFILENAME o; char *p;
    if (!names) { HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, 4096); if (!h) return; names = GlobalLock(h); }
    memset(&o, 0, sizeof o); names[0] = 0; lstrcpy(filter, text(T_FILTER)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
    if (nlist) { copy(dir, PATH_OF(order[cur]), PATH); *last_part(dir) = 0; if (strlen(dir) > 3) dir[strlen(dir) - 1] = 0; }
    o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = filter; o.nFilterIndex = 1; o.lpstrFile = names; o.nMaxFile = 4096;
    o.lpstrInitialDir = dir[0] ? dir : NULL; o.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT;
    if (GetOpenFileName(&o)) several(names, more);
}

static void save(void)
{
    static char name[PATH], filter[60]; OPENFILENAME o; char *p; HFILE f; u16 i; char b[PATH + 2];
    if (!nlist) return;
    memset(&o, 0, sizeof o); lstrcpy(filter, text(T_LISTS)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
    o.lStructSize = sizeof o; o.hwndOwner = win; o.lpstrFilter = filter; o.nFilterIndex = 1; o.lpstrFile = name; o.nMaxFile = sizeof name; o.lpstrDefExt = "m3u";
    o.Flags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileName(&o)) return;
    f = _lcreat(name, 0); if (f != HFILE_ERROR) {
        for (i = 0; i < nlist; i++) { u16 n; lstrcpy(b, PATH_OF(i)); strcat(b, "\r\n"); n = strlen(b); if (_lwrite(f, b, n) != n) { _lclose(f); f = HFILE_ERROR; break; } }
        if (f != HFILE_ERROR) _lclose(f);
    }
    if (f == HFILE_ERROR) MessageBox(win, text(T_ERROR + E_OPEN), "Lyra", MB_OK | MB_ICONEXCLAMATION);
}

static void remove_one(void)
{
    int i = (int)SendMessage(list, LB_GETCURSEL, 0, 0); u16 now, k; u8 playing;
    if (i < 0 || i >= (int)nlist) return;
    now = order[cur]; playing = now == (u16)i;
    if (playing) { stop(); close_song(); error = 0; }
    for (k = i; k + 1 < nlist; k++) fmemcpy(PATH_OF(k), PATH_OF(k + 1), PATH);
    nlist--; if (now > (u16)i || (now == nlist && now)) now--;
    SendMessage(list, LB_DELETESTRING, i, 0); if (nlist) SendMessage(list, LB_SETCURSEL, i < (int)nlist ? i : nlist - 1, 0);
    new_order(now); if (playing) caption(), repaint();
}

/* ---- the picture ---- */
#define BLACK RGB(0,0,0)
#define GREY RGB(192,192,192)
#define DARK RGB(128,128,128)
#define WHITE RGB(255,255,255)
#define GREEN RGB(0,255,0)
#define DIM RGB(0,128,0)
#define YELLOW RGB(255,255,0)
#define RED RGB(255,0,0)
#define CYAN RGB(0,255,255)
static int wide, tall, pressed = -1, pressed_in, knob_x, volume_drag, seek_drag; static u32 drag_ms; static int second_ = -2;
#define BAR_W 8
#define BARS_X (wide - 20 - BARS * BAR_W)
#define SEEK_Y 94
#define BUTTON_Y 110
#define BUTTON_W 36
#define BUTTON_H 26
#define VOL_X (wide - 118)
#define LIST_Y 144

static void box(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r; r.left = x; r.top = y; r.right = x + w; r.bottom = y + h; SetBkColor(dc, c); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); }
static void edge(HDC dc, int x, int y, int w, int h, COLORREF a, COLORREF b) { box(dc, x, y, w, 1, a); box(dc, x, y, 1, h, a); box(dc, x, y + h - 1, w, 1, b); box(dc, x + w - 1, y, 1, h, b); }

static void digit(HDC dc, int x, int y, int n)  /* seven segments; 10: nothing */
{
    static const u8 on[11] = { 0x3F, 6, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 7, 0x7F, 0x6F, 0 };
    static const u8 at[7][4] = { { 2, 0, 11, 3 }, { 12, 2, 3, 11 }, { 12, 15, 3, 11 }, { 2, 25, 11, 3 }, { 0, 15, 3, 11 }, { 0, 2, 3, 11 }, { 2, 13, 11, 2 } };
    int i; for (i = 0; i < 7; i++) box(dc, x + at[i][0], y + at[i][1], at[i][2], at[i][3], on[n] >> i & 1 ? GREEN : BLACK);
}

static void draw_time(HDC dc)
{
    int s = second_ < 0 ? 0 : second_, m = s / 60; s %= 60; if (m > 99) m = 99;
    digit(dc, 18, 18, m > 9 ? m / 10 : 10); digit(dc, 37, 18, m % 10); box(dc, 56, 25, 3, 3, GREEN); box(dc, 56, 36, 3, 3, GREEN); digit(dc, 63, 18, s / 10); digit(dc, 82, 18, s % 10);
}

static void draw_bar(HDC dc, int i, int from, int to, u8 all)           /* only what changes */
{
    int k, x = BARS_X + i * BAR_W;
    if (all) { from = 0; for (k = to; k <= BAR_TOP; k++) box(dc, x, 78 - k * 4, BAR_W - 2, 3, BLACK); }
    for (k = from; k < to; k++) box(dc, x, 78 - k * 4, BAR_W - 2, 3, k > 12 ? RED : k > 9 ? YELLOW : GREEN);
    for (k = to; k < from; k++) box(dc, x, 78 - k * 4, BAR_W - 2, 3, BLACK);
}

static int knob_at(u32 ms)
{
    u32 all = loaded && song.ms ? song.ms : 1; if (ms > all) ms = all;
    while (all > 60000ul) { all >>= 1; ms >>= 1; }
    return 12 + (int)(ms * (u16)(wide - 24 - 10) / all);
}
static void draw_seek(HDC dc) { box(dc, 8, SEEK_Y - 1, wide - 16, 14, GREY); edge(dc, 12, SEEK_Y + 4, wide - 24, 4, DARK, WHITE); box(dc, 13, SEEK_Y + 5, wide - 26, 2, BLACK);
    if (loaded) { box(dc, knob_x, SEEK_Y, 10, 12, GREY); edge(dc, knob_x, SEEK_Y, 10, 12, WHITE, BLACK); box(dc, knob_x + 4, SEEK_Y + 2, 1, 8, DARK); } }

static void triangle(HDC dc, int x, int y, int h, int way) { int i, n = h / 2; for (i = 0; i <= n; i++) box(dc, way > 0 ? x + i : x + n - i, y + i, 1, h - 2 * i, BLACK); }

static void draw_button(HDC dc, int i)
{
    int x = 8 + i * (BUTTON_W + 2), y = BUTTON_Y, in = pressed == i && pressed_in;
    box(dc, x, y, BUTTON_W, BUTTON_H, GREY); edge(dc, x, y, BUTTON_W, BUTTON_H, BLACK, BLACK);
    if (in) edge(dc, x + 1, y + 1, BUTTON_W - 2, BUTTON_H - 2, DARK, GREY); else { edge(dc, x + 1, y + 1, BUTTON_W - 2, BUTTON_H - 2, WHITE, DARK); edge(dc, x + 2, y + 2, BUTTON_W - 4, BUTTON_H - 4, GREY, DARK); }
    x += in + BUTTON_W / 2; y += in + 7;
    switch (i) {
    case 0: box(dc, x - 8, y, 2, 12, BLACK); triangle(dc, x - 6, y, 12, -1); triangle(dc, x + 1, y, 12, -1); break;
    case 1: if (state == PLAYING || tries) { box(dc, x - 5, y, 4, 12, BLACK); box(dc, x + 2, y, 4, 12, BLACK); } else triangle(dc, x - 3, y, 12, 1); break;
    case 2: box(dc, x - 5, y + 1, 10, 10, BLACK); break;
    case 3: triangle(dc, x - 8, y, 12, 1); triangle(dc, x - 1, y, 12, 1); box(dc, x + 6, y, 2, 12, BLACK); break;
    case 4: { int k; for (k = 0; k < 7; k++) box(dc, x - k, y + k, 2 * k + 1, 1, BLACK); box(dc, x - 6, y + 9, 13, 2, BLACK); } break;
    }
}

static void draw_volume(HDC dc)
{
    int i; for (i = 0; i < 20; i++) { int h = 4 + i; box(dc, VOL_X + i * 5, BUTTON_Y + BUTTON_H - 1 - h, 4, h, i < volume ? RGB(0, 0, 128) : DARK); }
}

static void line_text(HDC dc, int x, int y, int w, int h, char FAR *s, COLORREF c, HFONT f, UINT how)
{
    RECT r; HFONT old = SelectObject(dc, f); r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); DrawText(dc, s, -1, &r, how | DT_NOPREFIX); SelectObject(dc, old);
}

static void paint(HDC dc)
{
    int i; char b[40]; RECT r; GetClientRect(win, &r); wide = r.right; tall = r.bottom;
    box(dc, 0, 0, wide, 8, GREY); box(dc, 0, 8, 8, 84, GREY); box(dc, wide - 8, 8, 8, 84, GREY); box(dc, 0, 92, wide, tall - 92, GREY);
    box(dc, 9, 9, wide - 18, 82, BLACK); edge(dc, 8, 8, wide - 16, 84, DARK, WHITE);
    draw_time(dc);
    if (loaded) { u32 s = song.ms / 1000; wsprintf(b, "%lu:%02u", s / 60, (u16)(s % 60)); line_text(dc, 16, 52, 82, 16, b, DIM, plain, DT_RIGHT | DT_SINGLELINE); }
    line_text(dc, 16, 52, 40, 16, state == PAUSED ? "II" : "", GREEN, bold, DT_LEFT | DT_SINGLELINE);
    b[0] = 0; if (repeat) strcat(b, "R  "); if (shuffle) strcat(b, "Z");
    line_text(dc, 16, 70, 82, 16, b, YELLOW, plain, DT_LEFT | DT_SINGLELINE);
    i = BARS_X - 118;
    if (error) line_text(dc, 112, 16, i, 66, text(error), YELLOW, plain, DT_WORDBREAK);
    else if (!loaded && nlist) { char t[60]; wsprintf(t, text(nlist == 1 ? T_SONG : T_SONGS), nlist); line_text(dc, 112, 16, i, 66, t, GREEN, plain, DT_WORDBREAK); }
    else if (!loaded) line_text(dc, 112, 16, i, 66, text(T_HINT), GREEN, plain, DT_WORDBREAK);
    else {
        line_text(dc, 112, 16, i, 48, song.name[0] ? (LPSTR)song.name : last_part(PATH_OF(order[cur])), GREEN, bold, DT_WORDBREAK);
        line_text(dc, 112, 68, i, 16, song.what, CYAN, plain, DT_SINGLELINE);
    }
    for (i = 0; i < BARS; i++) draw_bar(dc, i, 0, shown[i], 1);
    knob_x = knob_at(seek_drag ? drag_ms : position()); draw_seek(dc);
    for (i = 0; i < 5; i++) draw_button(dc, i);
    draw_volume(dc);
}

static void adlib_bars(void)                    /* each voice that sounds, where its note is */
{
    static const u8 op[9] = { 3, 4, 5, 11, 12, 13, 19, 20, 21 }; u8 i, b, l; u16 f, n;
    for (i = 0; i < 9; i++) {
        b = ad_reg[0xB0 + i]; l = 63 - (ad_reg[0x40 + op[i]] & 63);
        if (voice_hits[i] != ad_hits[i]) { voice_hits[i] = ad_hits[i]; voice_level[i] = l > 60 ? 15 : l >> 2; }
        else if (voice_level[i] && !(b & 32)) voice_level[i] = voice_level[i] > 2 ? voice_level[i] - 2 : 0;
        else if (voice_level[i] > 4) voice_level[i]--;
        f = (u16)(b & 3) << 8 | ad_reg[0xA0 + i]; n = (b >> 2 & 7) * 2; if (f >= 724) n += 2; else if (f >= 512) n++; else if (f < 362 && n) n--;
        n = n > 1 ? n - 1 : 0; if (n >= BARS) n = BARS - 1;
        l = voice_level[i]; if (l > bar[n]) bar[n] = l;
        if (l > 4) { if (n && bar[n - 1] < l / 2) bar[n - 1] = l / 2; if (n < BARS - 1 && bar[n + 1] < l / 2) bar[n + 1] = l / 2; }
    }
}

static void tick(void)
{
    HDC dc; u8 i, *p; int s, k; u32 at;
    pump();
    if (tries && state == PAUSED && !--wait_error) { state = STOPPED; start(from_ms); if (tries) wait_error = 8; else wait_error = 0; repaint(); }
    else if (tries && state == PAUSED && wait_error > 8) wait_error = 8;
    if (!tries && wait_error && !--wait_error) { next_song(1, 1); return; }
    at = position(); s = state == STOPPED ? -1 : (int)(at / 1000); k = knob_at(seek_drag ? drag_ms : at);
    memset(bar, 0, BARS);
    if (state == PLAYING) {
        if (song.kind == K_OPL) adlib_bars();
        else if (queued) { p = bar_buf[tail][since() > buf_ms(1) / 2]; memcpy(bar, p, BARS); }
    }
    if (IsIconic(win) || !IsWindowVisible(win)) return;
    dc = GetDC(win);
    if (s != second_) { second_ = s; draw_time(dc); }
    if (k != knob_x) { knob_x = k; draw_seek(dc); }
    for (i = 0; i < BARS; i++) { u8 now = bar[i]; if (shown[i] > now + 1) now = shown[i] - 1 - (shown[i] > 8); if (now != shown[i]) { draw_bar(dc, i, shown[i], now, 0); shown[i] = now; } }
    ReleaseDC(win, dc);
}

/* ---- the window ---- */
static void ini(char *key, int v) { char b[8]; wsprintf(b, "%d", v); WritePrivateProfileString("Lyra", key, b, "LYRA.INI"); }
static void checks(void) { CheckMenuItem(menu, M_REPEAT, repeat ? MF_CHECKED : MF_UNCHECKED); CheckMenuItem(menu, M_SHUFFLE, shuffle ? MF_CHECKED : MF_UNCHECKED); }

static void files(void)
{
    static const char *const e[] = { "mod", "s3m", "mid", "rmi", "imf", "wlf", "cmf", "dro", "vgm", "mus", "m3u" }; char me[90], line[100]; u8 i;
    GetModuleFileName(inst, me, sizeof me);
    for (i = 0; i < sizeof e / sizeof *e; i++) { wsprintf(line, "%s ^.%s", (LPSTR)me, (LPSTR)e[i]); WriteProfileString("Extensions", e[i], line); }
    SendMessage(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM)(LPSTR)"Extensions");
    MessageBox(win, text(T_FILES), "Lyra", MB_OK | MB_ICONINFORMATION);
}

BOOL FAR PASCAL __export about(HWND d, UINT m, WPARAM p, LPARAM l)
{
    (void)l;
    if (m == WM_INITDIALOG) return TRUE;
    if (m == WM_COMMAND && (p == IDOK || p == IDCANCEL)) { EndDialog(d, 0); return TRUE; }
    return FALSE;
}

static void draw_now(void (*f)(HDC)) { HDC dc = GetDC(win); f(dc); ReleaseDC(win, dc); }

static void command(int id)
{
    int i;
    switch (id) {
    case M_OPEN: ask(0); break;
    case M_ADD: ask(1); break;
    case M_SAVE: save(); break;
    case M_FILES: files(); break;
    case M_EXIT: SendMessage(win, WM_CLOSE, 0, 0); break;
    case M_PLAY: play_pause(); break;
    case M_STOP: stop(); break;
    case M_PREV: if (position() > 3000) seek(0); else next_song(-1, 0); break;
    case M_NEXT: next_song(1, 0); break;
    case M_BACK: { u32 p = position(); seek(p > 10000 ? p - 10000 : 0); break; }
    case M_AHEAD: { u32 p = position() + 10000; if (p < song.ms) seek(p); break; }
    case M_LOUDER: case M_QUIETER: set_volume(volume + (id == M_LOUDER ? 1 : -1)); ini("Volume", volume); draw_now(draw_volume); break;
    case M_REPEAT: repeat = !repeat; ini("Repeat", repeat); checks(); repaint(); break;
    case M_SHUFFLE: shuffle = !shuffle; ini("Shuffle", shuffle); checks(); if (nlist) new_order(order[cur]); repaint(); break;
    case M_THIS: i = (int)SendMessage(list, LB_GETCURSEL, 0, 0);
        if (i >= 0 && i < (int)nlist) { u16 was = order[cur], k; loaded = 0; line_of(was); for (k = 0; k < nlist && order[k] != (u16)i; k++) ; cur = k; play_cur(); }
        break;
    case M_REMOVE: remove_one(); break;
    case M_CLEAR: clear(); fill_list(); caption(); repaint(); break;
    case M_LANGUAGE: {
        HMENU old = menu; lang = lang == ENGLISH ? SPANISH : ENGLISH; WritePrivateProfileString("Lyra", "Language", lang == ENGLISH ? "en" : "es", "LYRA.INI");
        menu = LoadMenu(inst, MAKEINTRESOURCE(lang)); SetMenu(win, menu); DestroyMenu(old); checks(); repaint(); break; }
    case M_ABOUT: { FARPROC f = MakeProcInstance((FARPROC)about, inst); DialogBox(inst, MAKEINTRESOURCE(lang), win, (DLGPROC)f); FreeProcInstance(f); break; }
    }
}

static void mouse(int x, int y, u8 what)        /* 0 down, 1 moved, 2 up */
{
    static const int cmd[5] = { M_PREV, M_PLAY, M_STOP, M_NEXT, M_OPEN }; int i, in; HDC dc;
    if (!what) {
        if (y >= BUTTON_Y && y < BUTTON_Y + BUTTON_H && x >= 8 && x < 8 + 5 * (BUTTON_W + 2)) { pressed = (x - 8) / (BUTTON_W + 2); pressed_in = 1; }
        else if (y >= BUTTON_Y - 2 && y < BUTTON_Y + BUTTON_H + 2 && x >= VOL_X - 6 && x < VOL_X + 106) volume_drag = 1;
        else if (y >= SEEK_Y - 2 && y < SEEK_Y + 14 && loaded && state != STOPPED) seek_drag = 1;
        else return;
        SetCapture(win);
    }
    dc = GetDC(win);
    if (pressed >= 0) {
        i = pressed; in = y >= BUTTON_Y && y < BUTTON_Y + BUTTON_H && x >= 8 + i * (BUTTON_W + 2) && x < 8 + i * (BUTTON_W + 2) + BUTTON_W;
        if (what == 2) pressed = -1;
        if (in != pressed_in || what != 1) { pressed_in = in; draw_button(dc, i); }
        if (what == 2 && in) PostMessage(win, WM_COMMAND, cmd[i], 0);
    } else if (volume_drag) {
        set_volume((x - VOL_X + 5) / 5); draw_volume(dc); if (what == 2) { volume_drag = 0; ini("Volume", volume); }
    } else if (seek_drag) {
        i = x - 17; if (i < 0) i = 0; in = wide - 34; if (i > in) i = in;
        drag_ms = song.ms / (u16)in * (u16)i + song.ms % (u16)in * (u16)i / (u16)in;
        knob_x = knob_at(drag_ms); draw_seek(dc); if (what == 2) { seek_drag = 0; seek(drag_ms); }
    }
    ReleaseDC(win, dc); if (what == 2) ReleaseCapture();
}

static void all_off(void) { KillTimer(win, 1); close_song(); dev_close(); if (is_adlib) { ad_close(); is_adlib = 0; } state = STOPPED; }

#define WM_OPENATOM (WM_USER + 1)
LRESULT FAR PASCAL __export wndproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; char b[PATH]; u16 i, n;
    switch (m) {
    case WM_CREATE:
        list = CreateWindow("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 10, 10, w, (HMENU)ID_LIST, inst, NULL);
        SendMessage(list, WM_SETFONT, (WPARAM)plain, 0); return 0;
    case WM_COMMAND:
        if (LOWORD(l) == 0 || p != ID_LIST) command(p); else if (HIWORD(l) == LBN_DBLCLK) command(M_THIS);
        return 0;
    case WM_SETFOCUS: SetFocus(list); return 0;
    case WM_TIMER: tick(); return 0;
    case MM_WOM_DONE: pump(); return 0;
    case WM_LBUTTONDOWN: mouse((int)LOWORD(l), (int)HIWORD(l), 0); return 0;
    case WM_MOUSEMOVE: if (pressed >= 0 || volume_drag || seek_drag) mouse((int)LOWORD(l), (int)HIWORD(l), 1); return 0;
    case WM_LBUTTONUP: if (pressed >= 0 || volume_drag || seek_drag) mouse((int)LOWORD(l), (int)HIWORD(l), 2); return 0;
    case WM_SIZE:
        if (p != SIZE_MINIMIZED) { wide = LOWORD(l); tall = HIWORD(l); MoveWindow(list, 8, LIST_Y, wide - 16, tall - LIST_Y - 8, TRUE); InvalidateRect(w, NULL, FALSE); }
        return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO FAR *)l)->ptMinTrackSize.x = 400; ((MINMAXINFO FAR *)l)->ptMinTrackSize.y = 270; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &ps); paint(ps.hdc); EndPaint(w, &ps); return 0;
    case WM_DROPFILES:
        n = DragQueryFile((HDROP)p, 0xFFFF, NULL, 0);
        if (n == 1) { DragQueryFile((HDROP)p, 0, b, sizeof b); DragFinish((HDROP)p); open_path(b); return 0; }
        clear(); for (i = 0; i < n; i++) { DragQueryFile((HDROP)p, i, b, sizeof b); AnsiUpper(b); if (is_list(b)) add_list(b); else if (is_music(last_part(b))) add(b); }
        DragFinish((HDROP)p); fill_list(); new_order(0); if (nlist) play_cur(); else { caption(); repaint(); }
        return 0;
    case WM_OPENATOM: b[0] = 0; GlobalGetAtomName((ATOM)p, b, sizeof b); GlobalDeleteAtom((ATOM)p); if (b[0]) open_path(b); return 0;
    case WM_ENDSESSION: if (p) all_off(); return 0;
    case WM_DESTROY: all_off(); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, m, p, l);
}

int PASCAL WinMain(HINSTANCE h, HINSTANCE prev, LPSTR line, int how)
{
    WNDCLASS c; MSG m; HACCEL accel; HGLOBAL g; u8 i;
    inst = h;
    if (prev) {                                 /* it runs already: that one opens the file */
        char b[PATH]; win = FindWindow("Lyra", NULL);
        if (win) { while (*line == ' ' || *line == '"') line++; if (*line) { char t[PATH]; copy(t, line, PATH); i = (u8)strlen(t); while (i && (t[i - 1] == ' ' || t[i - 1] == '"')) t[--i] = 0; whole_path(b, t, NULL); PostMessage(win, WM_OPENATOM, GlobalAddAtom(b), 0); } if (IsIconic(win)) ShowWindow(win, SW_RESTORE); BringWindowToTop(win); }
        return 0;
    }
    { char b[8]; GetPrivateProfileString("Lyra", "Language", "en", b, sizeof b, "LYRA.INI"); if (!lstrcmpi(b, "es")) lang = SPANISH; }
    volume = (u8)GetPrivateProfileInt("Lyra", "Volume", 16, "LYRA.INI"); if (volume > 20) volume = 20;
    repeat = GetPrivateProfileInt("Lyra", "Repeat", 0, "LYRA.INI") != 0; shuffle = GetPrivateProfileInt("Lyra", "Shuffle", 0, "LYRA.INI") != 0;
    srand((u16)GetTickCount());
    if (!(g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (u32)MAX_LIST * PATH))) return 1; paths = GlobalLock(g);
    if (!(g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (u32)MAX_LIST * 2))) return 1; order = (u16 FAR *)GlobalLock(g);
    gm_bank = LockResource(LoadResource(h, FindResource(h, MAKEINTRESOURCE(1), RT_RCDATA))); if (!gm_bank) return 1;
    plain = GetStockObject(ANSI_VAR_FONT);
    bold = CreateFont(-13, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif"); if (!bold) bold = plain;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wndproc; c.hInstance = h; c.hIcon = LoadIcon(h, MAKEINTRESOURCE(1)); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "Lyra";
    if (!RegisterClass(&c)) return 1;
    menu = LoadMenu(h, MAKEINTRESOURCE(lang)); accel = LoadAccelerators(h, MAKEINTRESOURCE(1)); checks(); set_loud();
    win = CreateWindow("Lyra", "Lyra", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, 0, 460, 360, NULL, menu, h, NULL); if (!win) return 1;
    DragAcceptFiles(win, TRUE); SetTimer(win, 1, 55, NULL);
    ShowWindow(win, how); UpdateWindow(win);
    if (*line) open_path(line);
    for (;;) {
        if (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) break;
            if (!TranslateAccelerator(win, accel, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
        } else if (!pump()) WaitMessage();
    }
    if (bold != plain) DeleteObject(bold);
    for (i = 0; i < NBUF; i++) if (buf[i]) { HGLOBAL k = (HGLOBAL)LOWORD(GlobalHandle(FP_SEG(buf[i]))); GlobalUnlock(k); GlobalFree(k); }
    return m.wParam;
}
