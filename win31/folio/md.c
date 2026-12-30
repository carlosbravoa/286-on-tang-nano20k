/* md.c - Markdown, read and written.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Headings, lists, quotes, code, tables, links and emphasis become what Folio has for them.  What it has not - pictures, HTML, notes - stays
   as it is written, in the colour GREY, and goes back to the file just the same.  In a file read from Markdown
   - a quote has its margins QUOTE in from both sides, and each list INDENT more on the left;
   - code is in a font of one width: a paragraph for each line, with nothing after it; the first one is grey if it says what language it is;
   - a link is blue and underlined, and after it comes its address, in grey: " (address)";
   - a table is paragraphs with the same tabs; a line across is a centred row of dashes. */
#include "text.h"
#include "lay.h"
#include "file.h"
#define GREY 0x787878ul
#define BLUE 0xFF0000ul
#define QUOTE 500
#define INDENT 360
#define GAP 120                                 /* between paragraphs */
#define BIG 40000u
#define LINE 30000u
#define RULE 20
#define DELIMS 600
#define BOXES 24
/* a byte for each character: the six flags of FLAGS(), and */
#define F_CODE 64
#define F_HIDE 128
#define F_RAW 48                                /* raised and lowered at the same time */
#define F_LINK 52
#define RAW(f) (((f) & 52) == F_RAW)
#define LINK(f) (((f) & 52) == F_LINK)
#define EMPH (BOLD | ITALIC | STRIKE)
typedef struct { u16 pos, n; u8 c, can, whole, dead; } Delim;   /* can: 1 begin, 2 end; whole: how many there were */
typedef struct { u8 line[LINE + 4]; Delim d[DELIMS]; } Lines;
static Lines FAR *ln; static u8 FAR *T, FAR *F, FAR *O, FAR *defs; static u16 defs_n;
#define DEFS 32000u
static u8 spec[256];                            /* the characters that mean something in a line */
static Look grey_, base_; static u8 code_font;
static void room(void)
{
    const char *s = "\\`*_~[]!<&\n"; if (!ln) ln = (Lines FAR *)mem_big(sizeof(Lines)); if (!T) T = (u8 FAR *)mem_big(BIG); if (!F) F = (u8 FAR *)mem_big(BIG); if (!O) O = (u8 FAR *)mem_big(BIG); if (!ln || !T || !F || !O) fail(E_MEMORY);
    for (; *s; s++) spec[(u8)*s] = 1;
}
static u8 blank(u8 c) { return c <= 32 || c == 160; }
static u8 alnum(u8 c) { return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z'); }
static u8 mark_(u8 c) { return c > 32 && c < 127 && !alnum(c); }        /* those that a \ makes plain */
static u8 punct(u8 c) { return c < 127 ? mark_(c) : (c < 160 ? !(c == 131 || c == 138 || c == 140 || c == 142 || c == 154 || c == 156 || c >= 158 || c == 136) : c < 192 ? !(c == 160 || c == 170 || c == 173 || c == 178 || c == 179 || c == 181 || c == 185 || c == 186 || (c >= 188 && c <= 190)) : c == 215 || c == 247); }

/* ---- what is in a line ---- */
static u16 nd; static u8 none_[33];             /* no row of so many ` further on */
static struct { u16 pos, d; u8 image, off; } br[40]; static u8 nbr;
static struct { u16 pos, bit; } tags[16]; static u8 ntags;
#define REFS 400
static u16 refs[REFS], nrefs, ref_at;   /* definitions whose address goes in, in the order of the text; there T has a 1, or a 2 for a ] that is seen */
static void bits(u16 a, u16 b, u8 f) { u8 FAR *p = F + a; for (; a < b; a++, p++) if (!RAW(*p)) *p |= f; }
static void fill(u16 a, u16 b, u8 f) { if (b > a) fmemset(F + a, f, b - a); }
static void raw_all(u16 a, u16 b)               /* it was not what it seemed: as it is written */
{
    u16 i, k; for (i = a; i < b; i++) {
        if (T[i] == 1 || T[i] == 2) { T[i] = 2; F[i] = F_RAW; if (i + 1 < b && T[i + 1] == '[' && F[i + 1] & F_HIDE) while (++i < b && T[i] != ']') ; continue; }       /* its address is already there: the name stays hidden */
        if (T[i] == '&' && F[i] & F_HIDE) { for (k = i + 1; k < b && F[k] & F_HIDE; k++) ; if (k < b) T[k] = ';'; } F[i] = F_RAW;
    }
}
static u8 was_br(u16 i) { if (T[i] != NEWLINE) return 0; do i--; while (i && T[i] == ' '); return F[i] & F_HIDE && (T[i] == '/' || (T[i] | 32) == 'r'); }       /* the end of a <br> */
static u16 html(u16 i, u16 b)                   /* a tag begins there: what follows it, or 0 */
{
    u16 k = i + 1; u8 c, q; if (k >= b) return 0; c = T[k];
    if (c == '!' || c == '?') {
        if (c == '!' && k + 2 < b && T[k + 1] == '-' && T[k + 2] == '-') { k += 3; if (k < b && T[k] == '>') return k + 1; if (k + 1 < b && T[k] == '-' && T[k + 1] == '>') return k + 2; for (; k + 2 < b; k++) if (T[k] == '-' && T[k + 1] == '-' && T[k + 2] == '>') return k + 3; return 0; }
        if (c == '?') { for (k++; k + 1 < b; k++) if (T[k] == '?' && T[k + 1] == '>') return k + 2; return 0; } if (k + 1 >= b || !alnum(T[k + 1]) || T[k + 1] <= '9') return 0; for (; k < b; k++) if (T[k] == '>') return k + 1; return 0;
    }
    q = c == '/'; if (q && ++k >= b) return 0; if (!alnum(T[k]) || T[k] <= '9') return 0; while (k < b && (alnum(T[k]) || T[k] == '-')) k++;
    for (;;) {
        u8 sp = 0; while (k < b && T[k] <= 32) { k++; sp = 1; } if (k >= b) return 0; c = T[k]; if (c == '>') return k + 1; if (q) return 0; if (c == '/') return k + 1 < b && T[k + 1] == '>' ? k + 2 : 0; if (!sp || !(c == '_' || c == ':' || (alnum(c) && c > '9'))) return 0;
        while (k < b && (alnum(T[k]) || T[k] == '_' || T[k] == ':' || T[k] == '.' || T[k] == '-')) k++; { u16 e = k; while (e < b && T[e] <= 32) e++; if (e >= b || T[e] != '=') continue; for (e++; e < b && T[e] <= 32; e++) ; k = e; } if (k >= b) return 0; c = T[k];
        if (c == '"' || c == '\'') { for (k++; k < b && T[k] != c; k++) ; if (k >= b) return 0; k++; } else { u16 e = k; while (k < b && T[k] > 32 && T[k] != '"' && T[k] != '\'' && T[k] != '=' && T[k] != '<' && T[k] != '>' && T[k] != '`') k++; if (k == e) return 0; }
    }
}
static u8 tag_bit(u16 a, u16 b)                 /* <b>: 1, </b>: 1 + 128, <br>: 127 */
{
    static const struct { char n[7]; u8 f; } t[] = { { "b", BOLD }, { "strong", BOLD }, { "i", ITALIC }, { "em", ITALIC }, { "u", UNDER }, { "ins", UNDER }, { "s", STRIKE }, { "del", STRIKE }, { "strike", STRIKE }, { "sup", SUPER }, { "sub", SUB }, { "br", 127 }, { "br/", 127 }, { "br /", 127 } };
    char s[8]; u8 n = 0, i, end = 0; a++; if (T[a] == '/') { end = 128; a++; } for (b--; a < b && n < 7; a++) s[n++] = (char)lower[T[a]]; if (a < b) return 0; s[n] = 0; for (i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(s, t[i].n)) return end && t[i].f == 127 ? 0 : t[i].f | end; return 0;
}
static u16 autolink(u16 i, u16 b)               /* <address>: where the > is, or 0 */
{
    u16 k = i + 1, n = 0; u8 at = 0, c; if (k >= b || !alnum(T[k])) return 0; if (T[k] > '9') { while (k < b && (alnum(T[k]) || T[k] == '+' || T[k] == '.' || T[k] == '-')) { k++; n++; } if (k < b && T[k] == ':' && n >= 2 && n <= 32) { for (; k < b; k++) { c = T[k]; if (c == '>') return k; if (c <= 32 || c == '<') return 0; } return 0; } }
    for (k = i + 1; k < b; k++) { c = T[k]; if (c == '>') return at && T[k - 1] != '@' && T[k - 1] != '.' && T[k - 1] != '-' ? k : 0; if (c == '@') { if (at++ || k == i + 1) return 0; } else if (!(alnum(c) || c == '-' || c == '.') && (at || !strchr("!#$%&'*+/=?^_`{|}~", c))) return 0; } return 0;
}
static u8 entity(u16 *i, u16 b)                 /* &name; there: the character, or 0; i: where the ; is, or as it was if it is not one */
{
    static const char names[] = "amp&lt<gt>quot\"apos'nbsp\240copy\251reg\256trade\231hellip\205mdash\227ndash\226lsquo\221rsquo\222ldquo\223rdquo\224bull\225middot\267laquo\253raquo\273euro\200pound\243cent\242yen\245sect\247para\266deg\260plusmn\261times\327divide\367frac12\275frac14\274frac34\276micro\265iexcl\241iquest\277ordf\252ordm\272"
        "aacute\341eacute\351iacute\355oacute\363uacute\372ntilde\361uuml\374Aacute\301Eacute\311Iacute\315Oacute\323Uacute\332Ntilde\321Uuml\334agrave\340egrave\350ograve\362acirc\342ecirc\352icirc\356ocirc\364ccedil\347auml\344ouml\366Auml\304Ouml\326szlig\337aring\345oslash\370aelig\346";
    u16 k = *i + 1, n = 0; char s[10]; const char *p = names, *q; u32 v = 0; for (; k < b && n < 9 && (alnum(T[k]) || (!n && T[k] == '#')); k++) s[n++] = (char)T[k]; if (!n || k >= b) return 0; s[n] = 0;
    if (T[k] != ';') { for (; k < b && alnum(T[k]); k++) if (++n > 31) return 0; if (k >= b || T[k] != ';' || s[0] == '#') return 0; *i = k; return 0; }
    if (s[0] == '#') { u8 h = (s[1] | 32) == 'x', m; for (q = s + 1 + h; *q; q++) { m = (u8)(*q | 32); if (*q <= '9') m = *q - '0'; else if (h && m >= 'a' && m <= 'f') m = m - 'a' + 10; else return 0; v = h ? v << 4 | m : v * 10 + m; } if (!s[1 + h]) return 0; *i = k; if (v == 9) return 9; if (v < 32 || v > 0x10FFFFul || (v >= 127 && v < 160)) return 0; m = ansi_of(v); return m == '?' && v != '?' ? 0 : m; }
    while (*p) { for (q = p; alnum((u8)*q); q++) ; if ((u16)(q - p) == n && !strncmp(p, s, n)) { *i = k; return (u8)*q; } p = q + 1; } if (alnum((u8)s[0]) && s[0] > '9') *i = k; return 0;
}
static u16 address(u16 i, u16 b)                /* after ](: address "title" ); what follows it, or 0 */
{
    u8 c, q; u16 deep = 0; while (i < b && T[i] <= 32) i++; if (i >= b) return 0;
    if (T[i] == '<') { for (i++; i < b && T[i] != '>'; i++) { if (T[i] == '\n' || T[i] == '<') return 0; if (T[i] == '\\' && i + 1 < b) i++; } if (i >= b) return 0; i++; }
    else for (; i < b && (c = T[i]) > 32; i++) { if (c == '\\' && i + 1 < b && mark_(T[i + 1])) i++; else if (c == '(') deep++; else if (c == ')') { if (!deep) break; deep--; } } if (deep) return 0;
    q = i < b && T[i] <= 32; while (i < b && T[i] <= 32) i++; if (i >= b) return 0; if (T[i] == ')') return i + 1; c = T[i]; if (!q || !(c == '"' || c == '\'' || c == '(')) return 0; if (c == '(') c = ')';
    for (i++; i < b && T[i] != c; i++) if (T[i] == '\\' && i + 1 < b) i++; for (i++; i < b && T[i] <= 32; i++) ; return i < b && T[i] == ')' ? i + 1 : 0;
}
static u8 label(const u8 FAR *s, u16 n, char *to)       /* as it is looked for: small letters, one space; 0: it is none */
{
    u16 i = 0, k = 0; while (n && s[n - 1] <= 32) n--; while (i < n && s[i] <= 32) i++; if (i == n) return 0; for (; i < n; i++) { u8 c = s[i]; if (c == '[' || (c == ']' && s[i - 1] != '\\')) return 0; if (c <= 32) { if (to[k - 1] == ' ') continue; c = ' '; } if (k == 98) return 0; to[k++] = (char)lower[c]; } to[k] = 0; return 1;
}
/* a definition: how long it is, 1 if it was used and 2 if it was seen, where its address is, its label and the whole line */
static u16 def_of(const char *s)
{
    u16 at, k; for (at = 0; at < defs_n; at += defs[at] | (u16)defs[at + 1] << 8) { for (k = 0; s[k] && (u8)s[k] == defs[at + 5 + k]; k++) ; if (!s[k] && !defs[at + 5 + k]) return at; } return 0xFFFFu;
}
static u8 def_line(u16 i, u16 n, char *lab, u16 *rest)  /* [label]: address "title" in ln->line, from i */
{
    u8 FAR *s = ln->line; u16 k = i + 1, a, e; u8 c; if (i >= n || s[i] != '[' || (i + 1 < n && s[i + 1] == '^')) return 0; for (; k < n && s[k] != ']'; k++) if (s[k] == '\\') k++; if (k + 1 >= n || s[k + 1] != ':' || !label(s + i + 1, k - i - 1, lab)) return 0;
    for (k += 2; k < n && s[k] <= 32; k++) ; if (k >= n) return 0; a = k; if (s[k] == '<') { while (k < n && s[k] != '>') k++; if (k >= n) return 0; k++; } else while (k < n && s[k] > 32) k++;
    e = k; while (k < n && s[k] <= 32) k++; if (k < n) { if (k == e) return 0; c = s[k]; if (!(c == '"' || c == '\'' || c == '(')) return 0; if (c == '(') c = ')'; for (e = k + 1; e < n && s[e] != c; e++) if (s[e] == '\\') e++; if (e >= n) return 0; for (e++; e < n && s[e] <= 32; e++) ; if (e < n) return 0; } *rest = a; return 1;
}
static void def_add(u16 i, u16 n)
{
    char lab[100]; u16 rest, k, size; u8 FAR *p; while (n > i && ln->line[n - 1] <= 32) n--; if (!def_line(i, n, lab, &rest) || n - i > 1000 || def_of(lab) != 0xFFFFu) return; if (!defs && !(defs = (u8 FAR *)mem_big(DEFS))) fail(E_MEMORY);
    k = (u16)strlen(lab); size = 5 + k + 1 + n - i + 1; if (defs_n + size > DEFS) return; p = defs + defs_n; p[0] = (u8)size; p[1] = (u8)(size >> 8); p[2] = 0; rest = rest - i + k + 6; p[3] = (u8)rest; p[4] = (u8)(rest >> 8); fmemcpy(p + 5, lab, k + 1); fmemcpy(p + 6 + k, ln->line + i, n - i); p[size - 1] = 0; defs_n += size;
}
static void emphasis(u16 from)                  /* the rows of * _ ~ since then: which begin and which end */
{
    Delim FAR *d = ln->d; u16 i, j, bottom[3][2][3], x, y; u8 use, a, k, c; for (i = 0; i < 18; i++) (&bottom[0][0][0])[i] = from;
    for (j = from; j < nd; j++) {
        c = d[j].c; a = c == '*' ? 0 : c == '_' ? 1 : 2; k = d[j].can & 1;
        while (!d[j].dead && d[j].can & 2 && d[j].n) {
            for (i = j; i > bottom[a][k][d[j].whole % 3]; ) { i--; if (d[i].dead || d[i].c != c || !d[i].n || !(d[i].can & 1)) continue; if (a == 2 ? d[i].n == d[j].n : !((d[i].can & 2 || k) && !((d[i].whole + d[j].whole) % 3) && d[i].whole % 3)) goto pair; }
            bottom[a][k][d[j].whole % 3] = j; if (!k) d[j].dead = 1; break;
pair:       use = a == 2 ? (u8)d[j].n : d[i].n >= 2 && d[j].n >= 2 ? 2 : 1; d[i].n -= use; x = d[i].pos + d[i].n; y = d[j].pos; fill(x, x + use, F_HIDE); fill(y, y + use, F_HIDE); d[j].pos += use; d[j].n -= use; bits(x + use, y, a == 2 ? STRIKE : use == 2 ? BOLD : ITALIC); for (x = i + 1; x < j; x++) d[x].dead = 1;
        }
    }
    nd = from;
}
static void inline_(u16 a, u16 b, u8 cell)      /* T from a to b: F is what each character looks like */
{
    u16 i = a, k, n, e; u8 c, p, q, x; char lab[100]; nd = 0; nbr = ntags = 0; memset(none_, 0, sizeof none_); lab[0] = 0;
    while (i < b) {
        c = T[i]; if (!spec[c]) { F[i++] = 0; continue; }
        switch (c) {
        case '\\': if (i + 1 < b && T[i + 1] == '\n') { F[i] = F_HIDE; F[i + 1] = 0; T[i + 1] = NEWLINE; i += 2; } else if (i + 1 < b && mark_(T[i + 1])) { F[i] = F_HIDE; F[i + 1] = 0; i += 2; } else F[i++] = 0; break;
        case '\n': for (k = i; k > a && T[k - 1] == ' '; k--) F[k - 1] |= F_HIDE; T[i] = i - k >= 2 ? NEWLINE : ' '; F[i++] = 0; break;
        case '`': for (n = 0; i + n < b && T[i + n] == '`'; n++) ; k = b; if (n > 32 || !none_[n]) { for (k = i + n; k < b; k = e) { if (T[k] != '`') { e = k + 1; continue; } for (e = k; e < b && T[e] == '`'; e++) ; if (e - k == n) break; } }
            if (k >= b) { if (n < 33) none_[n] = 1; fill(i, i + n, 0); i += n; break; }
            fill(i, i + n, F_HIDE); fill(k, k + n, F_HIDE); i += n; fill(i, k, F_CODE); for (e = i, x = 0; e < k; e++) { if (T[e] == '\n') T[e] = ' '; if (T[e] != ' ') x = 1; } if (x && k - i > 1 && T[i] == ' ' && T[k - 1] == ' ') F[i] = F[k - 1] = F_HIDE; i = k + n; break;
        case '&': k = i; c = entity(&k, b); if (k == i) { F[i++] = 0; break; } if (c) { fill(i, k, F_HIDE); T[k] = c; F[k] = 0; } else fill(i, k + 1, F_RAW); i = k + 1; break;
        case '<': if ((k = autolink(i, b)) != 0) { F[i] = F[k] = F_HIDE; fill(i + 1, k, F_LINK); i = k + 1; break; } if (!(k = html(i, b))) { F[i++] = 0; break; }
            x = tag_bit(i, k); for (e = i; e < k; e++) if (T[e] == '\n') T[e] = NEWLINE; fill(i, k, F_RAW); if (x == 127) { if (!cell) { fill(i, k, F_HIDE); T[k - 1] = NEWLINE; F[k - 1] = 0; } }
            else if (x & 128) { for (n = ntags; n; ) if (tags[--n].bit == (x & 127) && (!nbr || tags[n].pos > br[nbr - 1].pos)) { e = tags[n].pos; for (ntags = (u8)n; T[e] != '>'; e++) F[e] = F_HIDE; F[e] = F_HIDE; if (!(x & 48)) bits(e, i, x & 127); else for (; e < i; e++) if (!(F[e] & 48)) F[e] |= x & 127; fill(i, k, F_HIDE); break; } }
            else if (x && ntags < 16) { tags[ntags].pos = i; tags[ntags++].bit = x; } i = k; break;
        case '*': case '_': case '~': for (n = 1; i + n < b && T[i + n] == c; n++) ; fill(i, i + n, 0); if (nd >= DELIMS || (c == '~' && n > 2) || n > 255) { i += n; break; }
            p = i > a ? T[i - 1] : 32; if (p <= 2) p = ']'; q = i + n < b ? T[i + n] : 32; x = 0; if (!blank(q) && (!punct(q) || blank(p) || punct(p))) x = 1; if (!blank(p) && (!punct(p) || blank(q) || punct(q))) x |= 2; if (c == '_' && x == 3) x = punct(p) ? punct(q) ? 3 : 1 : punct(q) ? 2 : 0;
            if (x) { Delim FAR *d = ln->d + nd++; d->pos = i; d->n = n; d->whole = (u8)n; d->c = c; d->can = x; d->dead = 0; } i += n; break;
        case '!': F[i++] = 0; if (i >= b || T[i] != '[') break; x = 1; goto bracket;
        case '[': x = 0; bracket: F[i] = 0; if (nbr == 40) { fmemmove(br, br + 1, sizeof br - sizeof br[0]); nbr--; } br[nbr].pos = i++; br[nbr].d = nd; br[nbr].image = x; br[nbr++].off = 0; break;
        case ']': F[i] = 0; if (!nbr) { i++; break; } nbr--; k = br[nbr].pos; if (br[nbr].off) { i++; break; } p = br[nbr].image; e = 0; q = 0; n = 0xFFFFu;
            if (i + 1 < b && T[i + 1] == '(') e = address(i + 2, b);
            if (!e) {
                if (i + 1 < b && T[i + 1] == '[') { for (e = i + 2; e < b && T[e] != ']' && T[e] != '['; e++) if (T[e] == '\\') e++; if (e < b && T[e] == ']') { q = e > i + 2; if (e == i + 2 ? label(T + k + 1, i - k - 1, lab) : label(T + i + 2, e - i - 2, lab)) n = def_of(lab); e++; } else e = 0; if (n == 0xFFFFu) e = 0; }
                if (!e && defs_n && !q && label(T + k + 1, i - k - 1, lab) && (n = def_of(lab)) != 0xFFFFu) e = i + 1;
                if (e && nrefs == REFS) e = 0; if (!e) { if (!p && T[k + 1] == '^' && i > k + 2) { fill(k, i + 1, F_RAW); nd = br[nbr].d; } i++; break; }
            }
            { u16 z; for (x = i == k + 1, z = k + 1; z < i && !x; z++) if (F[z] & 52 || was_br(z)) x = 1; if (x) for (z = k + 1; z < i; z++) if (was_br(z)) T[z] = '>'; }       /* a link around a picture or HTML stays as it is written */
            if (p) k--; if (p || x) { nd = br[nbr].d; raw_all(k, i); fill(i, e, F_RAW); } else { emphasis(br[nbr].d); { u16 z; for (z = k + 1; z < i; z++) F[z] = (F[z] & ~UNDER & ~F_RAW) | F_LINK; } F[k] = F_HIDE; fill(i, e, F_RAW); }
            while (ntags && tags[ntags - 1].pos > k) ntags--;
            if (n != 0xFFFFu) { refs[nrefs++] = n; defs[n + 2] |= 1; if (p || x) T[i] = 2; else { T[i] = 1; F[i] = F_HIDE; } fill(i + 1, e, F_HIDE); } else { if (!p && !x) T[i] = ' '; for (n = i; n < e; n++) if (T[n] == '\n') T[n] = ' '; }
            if (!p) for (n = 0; n < nbr; n++) if (!br[n].image) br[n].off = 1; i = e; break;
        }
    }
    emphasis(0);
}

/* ---- what is read becomes paragraphs ---- */
static Look look_of(u8 f)
{
    Look l = base_; if (RAW(f)) { FONT(l) = FONT(base_); COLOUR(l) = COLOUR(grey_); return l; } if (LINK(f)) { FLAGS(l) |= (f & EMPH) | UNDER; COLOUR(l) = colour_of(BLUE); } else FLAGS(l) |= f & 63;
    if (f & F_CODE) { if (FONT(l) == FONT(plain_look) && SIZE(l) == SIZE(plain_look) && SIZE(l) > 4) SIZE(l) -= 4; FONT(l) = code_font; } return l;
}
static void show(u16 a, u16 b)                  /* T from a to b, that inline_ has read */
{
    u16 i = a, k, n; u8 f; while (i < b) {
        f = F[i]; if (T[i] <= 2 && T[i] && ref_at < nrefs) { n = refs[ref_at++]; n += defs[n + 3] | (u16)defs[n + 4] << 8; for (k = n; defs[k]; k++) ; b_text((const u8 FAR *)(T[i] == 1 ? " (" : "]("), 2, look_of(F_RAW)); b_text(defs + n, k - n, look_of(F_RAW)); b_text((const u8 FAR *)")", 1, look_of(F_RAW)); i++; continue; }
        if (f & F_HIDE) { i++; continue; } for (k = i + 1; k < b && F[k] == f && T[k] > 2; k++) ; b_text(T + i, k - i, look_of(f)); i = k;
    }
}
static struct { u8 kind, delim, literal; u16 width; u32 num; } box[BOXES + 1], old_[BOXES + 1]; static u8 nbox;       /* where the line is: kind NO_LIST is a quote.  old_: the item before, there */
static Seq *to_; static u8 pending;                              /* the item has no paragraph yet */
static u16 last_after; static u8 last_item;     /* of the paragraph before: what is after it; it was in a list */
enum { L_NONE, L_PARA, L_CODE, L_FENCE, L_HTML, L_ROWS };
static u8 heads, leaf, first_, fence_c, fence_n, fence_in, html_kind, ncell; static u16 tn, tl, holes; static u8 aligned[32]; static Props hp;
/* leaf: what is being read, in T up to tn; tl: its last line; first_: of the code; holes: empty lines in it; heads: the first row of a table is to come; hp: of the HTML */
static u16 li, ln_n, col; static u8 virt;       /* in the line: where, how long, the column, and columns left of a tab */
static void place(Props *p, u16 after)          /* margins, list and what is above */
{
    u8 i, q = 0, l = 0, in = 0; *p = plain; p->flags = 0; for (i = 0; i < nbox; i++) if (box[i].kind) l++; else q++; p->right = q * QUOTE; p->left = q * QUOTE + l * INDENT; p->after = after;
    if (pending && nbox) { in = 1; i = nbox - 1; p->first = -INDENT; p->level = MIN(l, 4) - 1; if (box[i].kind == NUMBER && !box[i].literal && number_next(to_, p, to_->count) != box[i].num) box[i].literal = 1;     /* not the number that Folio would show */
        if (!box[i].literal) { p->list = box[i].kind; } else { char s[12]; u32 v = box[i].num; u8 k = 12; p->level = 0; s[--k] = 9; s[--k] = box[i].delim; do { s[--k] = (char)('0' + (u16)(v % 10)); v /= 10; } while (v && k); b_text((const u8 FAR *)s + k, 12 - k, base_); } }
    if (!last_after && !(in && last_item)) p->before = last_item && l ? GAP / 2 : GAP; pending = 0; last_after = after; last_item = in || (l && last_item); if (full) fail(E_MEMORY);
}
static void no_item(void) { Props p; if (!pending) return; base_ = plain_look; place(&p, 0); b_para(&p, plain_look); }        /* it is empty, or begins with what has to be in a paragraph of its own */
static void heading(u8 n, u16 a, u16 b)
{
    Props p; u8 k = MIN(n, 3); base_ = LOOK(font_of("Arial"), st_[k].size - (n > 3 ? (n - 3) * 2 : 0), BOLD, 0); nrefs = ref_at = 0; inline_(a, b, 0); place(&p, st_[k].after); p.style = k; p.before = st_[k].before; p.flags |= KEEP_NEXT; show(a, b); b_para(&p, base_); base_ = plain_look;
}
static void text_out_(u16 a, u16 b, u16 after)
{
    Props p; u16 k = a; base_ = plain_look; while (b > a && T[b - 1] <= 32) b--; if (a == b) return; nrefs = ref_at = 0; if (pending && b - a > 3 && T[a] == '[' && (T[a + 1] == ' ' || (T[a + 1] | 32) == 'x') && T[a + 2] == ']' && T[a + 3] <= 32) { fill(a, a + 3, F_RAW); k = a + 3; }
    inline_(k, b, 0); place(&p, after); show(a, b); b_para(&p, base_);
}
static void rows_out(u8 more)                   /* cells end with a 5, rows with a 6; more: there are others to come, that did not fit */
{
    static Props p; static Look l; u16 w_[32], n, k, a, i, sum = 0, wide, x, v; u8 c; memset(w_, 0, sizeof w_); if (heads) no_item(); nrefs = ref_at = 0; base_ = plain_look;
    for (a = k = 0, c = 0; k < tn; k++) if (T[k] == 6) { a = k + 1; c = 0; } else if (T[k] == 5) { x = nrefs; inline_(a, k, 1); for (n = 0; x < nrefs; x++) { v = refs[x]; for (v += defs[v + 3] | (u16)defs[v + 4] << 8, n += 3; defs[v]; v++) n++; } for (i = a; i < k; i++) if (!(F[i] & F_HIDE) && T[i] > 2) n++; n = MIN(n, 60); w_[c] = MAX(w_[c], n); c++; a = k + 1; }
    if (heads) {
        for (c = 0; c < ncell; c++) sum += w_[c] += 3; place(&p, 0); wide = TEXT_W() - p.left - p.right; l = plain_look; k = 115; if (UMUL(sum, k) > wide) { if (SIZE(l) >= 24) SIZE(l) -= 6; k = 86; if (UMUL(sum, k) > wide) k = 0; }
        for (x = p.left, c = 0; c < ncell || c == 1; c++) { v = k ? w_[c] * k : (u16)(UMUL(w_[c], wide) / sum); if (c && p.ntabs < TABS) p.tab[p.ntabs++] = (aligned[c] == CENTRE ? x + v / 2 : aligned[c] == RIGHT ? x + v - 100 : x) | (u16)aligned[c] << 14; x += v; }
    }
    for (a = k = 0, c = 0; k < tn; k++) {
        if (T[k] == 6) { if (ncell == 1) b_text((const u8 FAR *)"\t", 1, base_); a = k + 1; c = 0; if (a == tn && !more) p.after = last_after = GAP; b_para(&p, base_); p.before = 0; heads = 0; if (full) fail(E_MEMORY); continue; } if (T[k] != 5) continue;
        base_ = l; if (heads) FLAGS(base_) |= BOLD; if (c++) b_text((const u8 FAR *)"\t", 1, base_); show(a, k); a = k + 1;
    }
    base_ = plain_look; last_item = 0;
}
static void done_with(u8 empty)                 /* what was being read; empty: because of an empty line */
{
    u8 l = leaf; leaf = L_NONE; if (l == L_PARA) { text_out_(0, tn, pending && !empty ? 0 : GAP); } else if (l == L_ROWS) rows_out(0); else if (l == L_HTML) { base_ = plain_look; b_para(&hp, look_of(F_RAW)); if (full) fail(E_MEMORY); } tn = 0;
}
static void boxes_to(u8 n) { if (n < nbox) { if (leaf) done_with(0); no_item(); old_[n] = box[n]; old_[n + 1].kind = 0; nbox = n; } }
static void start(u8 n) { if (leaf) done_with(0); boxes_to(n); old_[nbox].kind = 0; }   /* something begins, in the first n boxes */
static u16 indent(void) { u16 c = col + virt, i; for (i = li; i < ln_n; i++) if (ln->line[i] == ' ') c++; else if (ln->line[i] == 9) c = (c | 3) + 1; else break; return c - col; }
static u8 empty_line(void) { u16 i; for (i = li; i < ln_n; i++) if (ln->line[i] > 32) return 0; return 1; }
static void eat(u16 n) { while (n--) { if (virt) virt--; else if (li < ln_n && ln->line[li] == ' ') li++; else if (li < ln_n && ln->line[li] == 9) { li++; virt = 3 - (col & 3); } else return; col++; } }
static void code_line(u8 what)                  /* the rest of the line: 0 code, 1 what language it is */
{
    Props p; Look l = plain_look; u16 k; u8 i; no_item(); FONT(l) = code_font; if (SIZE(l) > 4) SIZE(l) -= 4; if (what) COLOUR(l) = COLOUR(grey_); base_ = plain_look; place(&p, 0); if (!first_) p.before = 0; first_ = last_item = 0;
    if (virt) b_text((const u8 FAR *)"   ", virt, l); b_text(ln->line + li, ln_n - li, l); for (k = li; k < ln_n && ln->line[k] != 9; k++) ; if (k < ln_n) for (i = 0; i < TABS; i++) p.tab[p.ntabs++] = p.left + (i + 1) * 960; b_para(&p, l); if (full) fail(E_MEMORY);
}
static u16 same(u16 i, u8 c) { u16 k = i; while (k < ln_n && ln->line[k] == c) k++; return k - i; }     /* how many of them */
static u8 rest_empty(u16 i) { for (; i < ln_n; i++) if (ln->line[i] > 32) return 0; return 1; }
static u8 is_rule(u16 i) { u8 c = ln->line[i], n = 0; if (c != '*' && c != '-' && c != '_') return 0; for (; i < ln_n; i++) if (ln->line[i] == c) { if (n < 3) n++; } else if (ln->line[i] > 32) return 0; return n == 3; }
static u8 has(u16 i, const char *s) { u16 n = (u16)strlen(s), k; for (; i + n <= ln_n; i++) { for (k = 0; k < n && lower[ln->line[i + k]] == (u8)s[k]; k++) ; if (k == n) return 1; } return 0; }
static const char *const ends[] = { NULL, NULL, "-->", "?>", ">", "]]>" };
static u8 html_ends(u16 i) { return html_kind == 1 ? has(i, "</script>") || has(i, "</pre>") || has(i, "</style>") || has(i, "</textarea>") : html_kind < 6 && has(i, ends[html_kind]); }
static u8 html_at(u16 i)                        /* 1 to 7: what kind of HTML begins there */
{
    static const char names[] = " address article aside base basefont blockquote body caption center col colgroup dd details dialog dir div dl dt fieldset figcaption figure footer form frame frameset h1 h2 h3 h4 h5 h6 head header hr html iframe legend li link main menu menuitem nav noframes ol optgroup option p param search section summary table tbody td tfoot th thead title tr track ul ";
    u8 FAR *s = ln->line; u16 k = i + 1, n; char b[16]; u8 m = 1, end; if (k >= ln_n) return 0; if (s[k] == '?') return 3; if (s[k] == '!') { if (k + 2 < ln_n && s[k + 1] == '-' && s[k + 2] == '-') return 2; if (s[k + 1] == '[' && k + 7 < ln_n && !fmemcmp(s + k + 1, "[CDATA[", 7)) return 5; return k + 1 < ln_n && alnum(s[k + 1]) ? 4 : 0; }
    end = s[k] == '/'; if (end) k++; b[0] = ' '; for (; k < ln_n && m < 14 && alnum(s[k]); k++) b[m++] = (char)lower[s[k]]; if (m == 1) return 0; b[m] = 0; if (k >= ln_n || s[k] <= 32 || s[k] == '>' || (s[k] == '/' && k + 1 < ln_n && s[k + 1] == '>')) { if (!end && (!strcmp(b, " pre") || !strcmp(b, " script") || !strcmp(b, " style") || !strcmp(b, " textarea"))) return 1; b[m] = ' '; b[m + 1] = 0; if (strstr(names, b)) return 6; }
    if (leaf == L_PARA) return 0; n = ln_n - i; fmemcpy(T, s + i, n); k = html(0, n); return k && rest_empty(i + k) ? 7 : 0;
}
static u16 trimmed(const u8 FAR *s, u16 n) { while (n && s[n - 1] <= 32) n--; return n; }
static u8 row(const u8 FAR *s, u16 n, u8 most)  /* how many cells; if most, they go to T, and what is too much to the last one */
{
    u16 i = 0, k; u8 c = 0; n = trimmed(s, n); while (i < n && s[i] <= 32) i++; if (i < n && s[i] == '|') i++; if (n > i && s[n - 1] == '|') { for (k = n - 1; k > i && s[k - 1] == '\\'; k--) ; if (!((n - 1 - k) & 1)) n--; }
    for (;;) {
        while (i < n && s[i] <= 32) i++; for (; i < n && (s[i] != '|' || (most && c + 1 == most)); i++) { if (s[i] == '\\' && i + 1 < n) { i++; if (s[i] != '|' && most) T[tn++] = '\\'; } if (most) T[tn++] = s[i]; }
        if (most) { while (tn && T[tn - 1] <= 32 && T[tn - 1] > 6) tn--; T[tn++] = 5; } if (c < 255) c++; if (i >= n) break; i++;
    }
    if (most) { for (; c < most; c++) T[tn++] = 5; T[tn++] = 6; } return c;
}
static u8 under_heads(u16 i)                    /* |:--|--:| there: how many, and aligned */
{
    u8 FAR *s = ln->line; u16 n = trimmed(s, ln_n); u8 c = 0, a, bar = 0; if (i < n && s[i] == '|') { i++; bar = 1; }
    while (i < n) { while (i < n && s[i] <= 32) i++; a = 0; if (i < n && s[i] == ':') { a = 1; i++; } if (i >= n || s[i] != '-' || c == 32) return 0; while (i < n && s[i] == '-') i++; if (i < n && s[i] == ':') { a |= 2; i++; } aligned[c++] = a == 3 ? CENTRE : a == 2 ? RIGHT : LEFT; while (i < n && s[i] <= 32) i++; if (i >= n) break; if (s[i++] != '|') return 0; bar = 1; } return bar ? c : 0;
}
static void line_in(void)
{
    u8 m = 0, c, opened = 0, k; u16 in, i, n; li = col = 0; virt = 0;
    for (; m < nbox; m++) {                     /* which boxes it goes on with */
        in = indent(); if (!box[m].kind) { for (i = li; i < ln_n && ln->line[i] <= 32; i++) ; if (in > 3 || i >= ln_n || ln->line[i] != '>') break; eat(in); li++; col++; if (indent()) eat(1); } else if (in >= box[m].width) eat(box[m].width); else if (!empty_line()) break;
    }
    if (leaf == L_FENCE) {
        if (m == nbox) { in = indent(); for (i = li; i < ln_n && ln->line[i] <= 32; i++) ; if (in < 4 && i < ln_n && ln->line[i] == fence_c && (n = same(i, fence_c)) >= fence_n && rest_empty(i + n)) { leaf = L_NONE; return; } eat(MIN(in, fence_in)); code_line(0); return; } leaf = L_NONE;
    }
    if (leaf == L_HTML) {
        if (m == nbox && !(html_kind >= 6 && empty_line())) { u8 z = NEWLINE; Look l; base_ = plain_look; l = look_of(F_RAW); b_text(&z, 1, l); if (virt) b_text((const u8 FAR *)"   ", virt, l); b_text(ln->line + li, ln_n - li, l); if (html_ends(li)) done_with(1); return; } done_with(1);
    }
    for (;;) {
        if (empty_line()) {
            if (opened) return; if (leaf == L_NONE && pending && m == nbox) { no_item(); boxes_to(nbox - 1); return; } if (leaf == L_CODE && m == nbox) { holes++; return; } if (leaf) done_with(1); boxes_to(m); return;
        }
        in = indent(); if (in > 3) { if (leaf == L_PARA) break; if (leaf != L_CODE || m < nbox) { start(m); leaf = L_CODE; first_ = 1; holes = 0; } eat(4); if (holes) { u16 a = li, b = ln_n; u8 v = virt; virt = 0; for (ln_n = li; holes; holes--) code_line(0); li = a; ln_n = b; virt = v; } code_line(0); return; }
        if (leaf == L_CODE) leaf = L_NONE; for (i = li; ln->line[i] <= 32; i++) ; c = ln->line[i];
        if (c == '>') { start(m); no_item(); if (nbox == BOXES) break; eat(in); li++; col++; if (indent()) eat(1); box[nbox].kind = NO_LIST; box[nbox].literal = 0; old_[++nbox].kind = 0; m = nbox; opened = 1; continue; }
        if (c == '#' && (n = same(i, '#')) <= 6 && (i + n >= ln_n || ln->line[i + n] <= 32)) { start(m); for (i += n; i < ln_n && ln->line[i] <= 32; i++) ; tn = trimmed(ln->line, ln_n); if (tn < i) tn = i; { u16 e = tn; while (e > i && ln->line[e - 1] == '#') e--; if (e == i || ln->line[e - 1] <= 32) tn = e; } while (tn > i && ln->line[tn - 1] <= 32) tn--; fmemcpy(T, ln->line + i, tn - i); heading((u8)n, 0, tn - i); tn = 0; return; }
        if ((c == '`' || c == '~') && (n = same(i, c)) >= 3) { u16 e = i + n, z; for (z = e; z < ln_n && ln->line[z] != '`'; z++) ; if (c == '~' || z >= ln_n) { start(m); leaf = L_FENCE; first_ = 1; fence_c = c; fence_n = (u8)MIN(n, 255); fence_in = (u8)in; while (e < ln_n && ln->line[e] <= 32) e++; ln_n = trimmed(ln->line, ln_n); if (e < ln_n) { li = e; virt = 0; code_line(1); } else no_item(); return; } }
        if (c == '<' && (k = html_at(i)) != 0) { start(m); leaf = L_HTML; html_kind = k; base_ = plain_look; place(&hp, GAP); b_text((const u8 FAR *)"   ", in, look_of(F_RAW)); b_text(ln->line + i, ln_n - i, look_of(F_RAW)); if (html_ends(k == 2 ? i + 2 : i)) done_with(1); return; }
        if (leaf == L_PARA && m == nbox && !opened) {
            if ((c == '=' || c == '-') && rest_empty(i + same(i, c))) { u8 h = c == '=' ? 1 : 2; leaf = L_NONE; n = trimmed(T, tn); heading(h, 0, n); old_[nbox].kind = 0; tn = 0; return; }
            if ((c == '|' || c == '-' || c == ':') && (k = under_heads(i)) != 0) { n = tn - tl; if (row(T + tl, n, 0) == k) { fmemcpy(O, T + tl, n); if (tl) text_out_(0, tl, GAP); tn = 0; leaf = L_ROWS; ncell = k; if (k == 1) aligned[1] = LEFT; heads = 1; row(O, n, k); return; } }
        }
        if (is_rule(i)) { Props p; start(m); base_ = plain_look; place(&p, GAP); p.align = CENTRE; fmemset(T, 151, RULE); b_text(T, RULE, base_); b_para(&p, base_); return; }
        {   u16 e = i; u32 v = 0; u8 kind = 0; if (c == '-' || c == '+' || c == '*') { kind = BULLET; e++; } else if (c >= '0' && c <= '9') { while (e < ln_n && e - i < 9 && ln->line[e] >= '0' && ln->line[e] <= '9') v = v * 10 + (ln->line[e++] - '0'); if (e < ln_n && (ln->line[e] == '.' || ln->line[e] == ')')) { kind = NUMBER; c = ln->line[e++]; } }
            if (kind && (e >= ln_n || ln->line[e] <= 32) && nbox < BOXES && !(leaf == L_PARA && m == nbox && (rest_empty(e) || (kind == NUMBER && v != 1)))) {
                u8 lit; u16 sp; if (leaf) done_with(0); boxes_to(m); no_item(); k = nbox; if (old_[k].kind == kind && old_[k].delim == c) { v = old_[k].num + 1; lit = old_[k].literal; } else lit = kind == NUMBER && v != 1;
                eat(in); li = e; col += e - i; box[k].kind = kind; box[k].delim = c; box[k].literal = lit; box[k].num = v; sp = indent(); if (empty_line()) sp = 1; else if (sp > 4) { eat(1); sp = 1; } else eat(sp); box[k].width = in + (e - i) + sp; old_[k].kind = 0; old_[++nbox].kind = 0; pending = 1; m = nbox; opened = 1; continue;
            } }
        break;
    }
    for (i = li; ln->line[i] <= 32; i++) ;
    if (leaf == L_ROWS && m == nbox) { if (tn + ln_n + 80 > BIG) { rows_out(1); tn = 0; } row(ln->line + i, ln_n - i, ncell); return; }
    if (leaf == L_PARA && tn + ln_n - i + 2 > BIG) done_with(1);
    if (leaf != L_PARA) { char lab[100]; start(m); if (def_line(i, trimmed(ln->line, ln_n), lab, &n) && (n = def_of(lab)) != 0xFFFFu) { defs[n + 2] |= 2; return; } leaf = L_PARA; tn = tl = 0; } else { T[tn++] = '\n'; tl = tn; }
    n = ln_n - i; fmemcpy(T + tn, ln->line + i, n); tn += n;
}
static u8 line_read(void)
{
    static u8 last; int c, k; u8 FAR *s = ln->line; u16 n = 0; while ((c = txt_get()) >= 0) { k = last; last = 0; if (c == 13 || c == 10) { if (c == 10 && k == 13) continue; last = (u8)c; ln_n = n; return 1; } s[n++] = (u8)c; if (n == LINE) { ln_n = n; return 1; } } last = 0; ln_n = n; return n != 0;
}
void md_read(Seq *to)
{
    u16 front = 0, n, i; int c; u8 more, FAR *p; room(); defs_n = 0; code_font = font_of("Courier New"); grey_ = plain_look; COLOUR(grey_) = colour_of(GREY); base_ = plain_look; b_begin(to); to_ = to; nbox = pending = leaf = last_item = 0; old_[0].kind = 0; last_after = GAP; tn = 0;
    if (txt_begin() != 1) {                     /* what is said about it before: where the [names] of links go, which can be at its end */
        for (n = 0; n < 200 && line_read(); n++) { if (ln_n == 3 && (!fmemcmp(ln->line, "---", 3) || (n && !fmemcmp(ln->line, "...", 3)))) { if (n) { front = n + 1; break; } } else if (!n) break; else if (n == 1) { for (i = 0; i < ln_n && ln->line[i] != ':'; i++) ; if (i == ln_n || ln->line[0] <= 32) break; } }
        txt_begin(); more = 1; while ((c = GETC()) >= 0) { if (more && c != ' ' && c != '>') { if (c == '[') { in_p--; if (!line_read()) break; for (i = 0; ln->line[i] != '['; i++) ; def_add(i, ln_n); continue; } more = 0; } if (c == 10 || c == 13) more = 1; }
    }
    txt_begin(); first_ = 1; for (n = 0; n < front && line_read(); n++) { li = 0; virt = 0; code_line(0); } while (line_read()) line_in(); if (leaf) done_with(1); no_item(); nbox = 0;
    for (i = more = 0; i < defs_n; i += defs[i] | (u16)defs[i + 1] << 8) if (defs[i + 2] == 2) { u8 z = NEWLINE; base_ = plain_look; if (more++) { b_text(&z, 1, look_of(F_RAW)); more = 1; } for (p = defs + i + 5; *p; p++) ; for (n = 1; p[n]; n++) ; b_text(p + 1, n - 1, look_of(F_RAW)); }        /* those that nothing uses */
    if (more) { Props q; place(&q, GAP); b_para(&q, plain_look); } defs_n = 0; if (!to->count) b_para(&plain, plain_look); b_end(); if (full) fail(E_MEMORY);
}

/* ---- writing ---- */
static u32 wide_fonts; static u16 on_; static u8 over;
static void o(u8 c) { if (on_ < BIG) O[on_++] = c; else over = 1; }
static void os(const char *s) { while (*s) o((u8)*s++); }
static void which_fonts(void) { u8 i; const char *n; wide_fonts = 0; for (i = 0; i < nfonts; i++) { n = fonts[i]; if (!strncmp(n, "Courier", 7) || !strcmp(n, "Fixedsys") || !strcmp(n, "Terminal") || !strncmp(n, "Consola", 7) || !strcmp(n, "Lucida Console") || strstr(n, " Mono") || strstr(n, "Typewriter")) wide_fonts |= 1ul << i; } }
static u8 fixed_font(Look l) { return (u8)(wide_fonts >> FONT(l) & 1); }
static u8 of_look(Look l, u8 strip)             /* the other way of look_of */
{
    u32 c = COLOUR(l) ? colours[COLOUR(l)] : 0; u8 f = FLAGS(l) & 63 & ~strip; if (c == GREY) return F_RAW; if (f & SUPER) f &= ~SUB; if (f & UNDER && (c == BLUE || c == 0xC16305ul)) f = F_LINK | (f & EMPH); if (fixed_font(l)) f |= F_CODE; return f;
}
static u8 emph(u8 g) { return RAW(g) || LINK(g) ? g & EMPH : g & 63; }
static u8 FAR *G;                               /* what the characters that are written look like */
static void flags_to(Rec FAR *r, u16 a, u16 b, u8 strip)
{
    Run FAR *q = RUNS(r); const u8 FAR *t = TEXT(r); u16 i = 0, k = 0, n = b - a, e; u8 f, g; G = ln->line; while (i < b) { e = MIN(i + q[k].n, b); if (e > a) { u16 s = MAX(i, a); fmemset(G + s - a, of_look(q[k].l, strip), e - s); } i += q[k++].n; }
#define THIN(j) (RAW(G[j]) || (!(G[j] & F_CODE) && blank(t[a + (j)])))
    for (i = 0; i < n; i = e) {                 /* spaces look as what is on both sides: a mark cannot be next to one */
        e = i + 1; if (!THIN(i)) continue; while (e < n && THIN(e)) e++; f = i && e < n ? emph(G[i - 1]) & emph(G[e]) : 0; for (k = i; k < e; k++) { g = G[k]; G[k] = RAW(g) ? F_RAW | (f & EMPH) : LINK(g) ? F_LINK | (f & EMPH) : f; }
    }
}
static u8 open_[8], nopen, mode;
static const char *sign(u8 bit, u8 end)
{
    switch (bit) { case BOLD: return mode < 2 ? "**" : mode > 2 ? "" : end ? "</b>" : "<b>"; case ITALIC: return mode == 0 ? "*" : mode == 1 ? "_" : mode > 2 ? "" : end ? "</i>" : "<i>"; case STRIKE: return mode < 2 ? "~~" : mode > 2 ? "" : end ? "</s>" : "<s>"; case UNDER: return end ? "</u>" : "<u>"; case SUPER: return end ? "</sup>" : "<sup>"; default: return end ? "</sub>" : "<sub>"; }
}
static void to(u8 e, u16 i, u16 n)              /* these are open from here on, the longest outside */
{
    u8 k, have = 0, b, best; u16 j, far_; for (k = 0; k < nopen && open_[k] & e; k++) have |= open_[k]; while (nopen > k) os(sign(open_[--nopen], 1));
    for (e &= ~have; e; e &= ~best) { for (b = 1, far_ = 0, best = 0; b < 64; b <<= 1) if (e & b) { for (j = i; j < n && emph(G[j]) & b; j++) ; if (!best || j > far_) { far_ = j; best = b; } } open_[nopen++] = best; os(sign(best, 0)); }
}
enum { IN_CELL = 1, IN_HEAD = 2 };
static u8 begins(const u8 FAR *t, u16 i, u16 n) /* t[i] is the first of a line, and would mean something: 1; 2: a number, and the . has to be marked */
{
    u8 c = t[i]; u16 k = i; if (c == '#') { while (k < n && t[k] == '#') k++; return k - i < 7 && (k == n || blank(t[k])); } if (c == '>' || c == '=' || c == '|') return 1; if (c == '*' || c == '_') return i + 1 == n || blank(t[i + 1]); if (c == '-' || c == '+' || c == ':') return i + 1 == n || blank(t[i + 1]) || t[i + 1] == c || t[i + 1] == '-' || t[i + 1] == ':' || t[i + 1] == '|';
    if (c >= '0' && c <= '9') { while (k < n && t[k] >= '0' && t[k] <= '9') k++; if (k - i < 10 && k < n && (t[k] == '.' || t[k] == ')') && (k + 1 == n || blank(t[k + 1]))) return 2; } return 0;
}
static u8 has_defs;                             /* the document ends with names of links, so that a [name] would be one */
static u8 needs(const u8 FAR *t, u16 i, u16 n, u8 how, u8 link)  /* a \ before it */
{
    u8 c = t[i], p = i ? t[i - 1] : 32, q = i + 1 < n ? t[i + 1] : 32; u16 k; switch (c) {
    case '\\': case '`': return 1; case '*': return !(blank(p) && blank(q)) || mode; case '_': return mode || !((alnum(p) || p >= 192) && (alnum(q) || q >= 192)) && !(blank(p) && blank(q));
    case '[': if (link || mode || q == '^') return 1; for (k = i + 1; k < n && t[k] != ']'; k++) ; if (has_defs) return k < n; return k + 1 < n && (t[k + 1] == '(' || t[k + 1] == '[' || t[k + 1] == ':' || LINK(G[k + 1])); case ']': return link; case '!': return q == '[' || (i + 1 < n && LINK(G[i + 1]) && !LINK(G[i])); case '<': return alnum(q) || q == '/' || q == '!' || q == '?';
    case '&': for (k = i + 1; k < n && (alnum(t[k]) || t[k] == '#'); k++) ; return k < n && k > i + 1 && t[k] == ';'; case '~': for (k = 0; k < n; k++) if (t[k] == '~' && k != i) return 1; return 0; case '|': return how & IN_CELL; case '#': if (!(how & IN_HEAD)) return 0; for (k = i; k < n && (t[k] == '#' || blank(t[k])); k++) ; return k == n; }
    return 0;
}
static u8 address_after(const u8 FAR *t, u16 j, u16 n) { u16 k; if (j + 3 > n || !RAW(G[j]) || t[j] != ' ' || t[j + 1] != '(') return 0; for (k = j + 2; k < n && RAW(G[k]); k++) if (t[k] == ')') return 1; return 0; }
static void make(const u8 FAR *t, u16 n, u8 how)        /* G says how they look; to O */
{
    u16 i, j, k, m; u8 g, c, start_ = 1, link = 0, keep = 0, e, two = 0; on_ = 0; over = nopen = 0;
    for (i = 0; i < n; i++) {
        g = G[i]; c = t[i];
        if (!i || g != G[i - 1]) {
            if (link && !LINK(g)) { to(keep, i, n); o(']'); link = 0; if (++i < n) c = t[i]; e = keep; }        /* the space before the ( */
            else { e = emph(g); if (LINK(g) && !link) {
                for (j = i, keep = EMPH; j < n && LINK(G[j]); j++) keep &= G[j];
                if (address_after(t, j, n)) { to(keep, i, n); o('['); link = 1; }
                else { for (k = i, m = 0; k < j; k++) { if (blank(t[k]) || t[k] == '<' || t[k] == '>') break; if (t[k] == '@' || (t[k] == ':' && k > i + 1)) m = 1; } if (k == j && m && alnum(t[i])) { to(keep, i, n); o('<'); for (; i < j; i++) o(t[i]); o('>'); i--; start_ = 0; continue; } for (k = i; k < j; k++) G[k] = (G[k] & ~F_RAW) | UNDER; g = G[i]; e = emph(g); }
            } if (RAW(g) && i && LINK(G[i - 1])) e = keep; }
            to(e, i, n);
        }
        if (g & F_CODE && !RAW(g)) {
            u16 run = 0, big = 0; for (j = i; j < n && G[j] == g; j++) { if (t[j] == '`') { run++; big = MAX(big, run); } else run = 0; } for (k = i, m = 0; k < j; k++) if (!blank(t[k])) m = 1; for (k = 0; k <= big; k++) o('`'); k = t[i] == '`' || t[j - 1] == '`' || (m && t[i] == 32 && t[j - 1] == 32); if (k) o(' ');
            for (; i < j; i++) { c = t[i]; if (c == '|' && how & IN_CELL) o('\\'); o(c == NEWLINE ? 32 : c); } if (k) o(' '); for (k = 0; k <= big; k++) o('`'); i--; start_ = 0; continue;
        }
        if (RAW(g)) { if (c == '|' && how & IN_CELL) o('\\'); o(c == NEWLINE ? how ? 32 : '\n' : c); start_ = c == NEWLINE; continue; }
        if (c == NEWLINE) { for (j = i + 1; j < n && t[j] <= 32 && t[j] != NEWLINE; j++) ; if (how || start_ || j == n || t[j] == NEWLINE) os("<br>"); else { while (on_ && O[on_ - 1] == ' ') on_--; os("  \n"); } start_ = 1; continue; }
        if (start_ && c <= 32) continue; if (start_ && !how) { k = begins(t, i, n); if (k == 1) o('\\'); two = k == 2; if (k == 1) { o(c); start_ = 0; continue; } } start_ = 0;
        if (two && (c == '.' || c == ')')) { o('\\'); two = 0; } else if (spec[c] || c == '|' || c == '#') { if (needs(t, i, n, how, link)) o('\\'); } if (c < 32 && c != 9) continue; o(c);
    }
    if (link) { to(0, n, n); o(']'); } to(0, n, n);
}
static u8 right(const u8 FAR *t, u16 n, u8 how) /* O is read as what it was made of */
{
    u16 i, k, m = on_; u8 f, g; for (i = k = 0; i < m; i++) if (O[i] == '\\' && how & IN_CELL && i + 1 < m && O[i + 1] == '|') ; else T[k++] = O[i]; m = k; inline_(0, m, how & IN_CELL);
    for (i = k = 0; ; i++, k++) {
        while (i < m && (F[i] & F_HIDE || blank(T[i]))) i++; while (k < n && blank(t[k])) k++; if (i == m || k == n) return i == m && k == n; if (T[i] != t[k]) return 0; f = F[i]; g = G[k]; if (RAW(g)) continue; if (RAW(f) || f != g) return 0;
    }
}
static void text_in(Rec FAR *r, u16 a, u16 b, u8 how, u8 strip)  /* that part of it to O, in the first way that is read as it was */
{
    const u8 FAR *t = TEXT(r); u16 i, n; u8 hard = 0, raw = 1; while (b > a && blank(t[b - 1])) b--; while (a < b && blank(t[a]) && t[a] != NEWLINE) a++; n = b - a; t += a; on_ = 0; if (!n) return; flags_to(r, a, b, strip);
    for (i = 0; i < n; i++) { if (spec[t[i]] || G[i]) hard = 1; if (!RAW(G[i])) raw = 0; } for (mode = 0; mode < 4; mode++) { make(t, n, how); if (!over && (raw || !hard || right(t, n, how))) return; }
}
static u8 is_code(u16 p) { Rec FAR *r = rec(p); u16 k; if (r->p.list || r->p.style || r->p.after || r->p.align) return 0; if (!r->nr) return fixed_font(r->last); for (k = 0; k < r->nr; k++) if (!fixed_font(RUNS(r)[k].l)) return 0; return 1; }
static u8 goes_on(u16 p) { Rec FAR *r, FAR *q; if (p + 1 >= doc.count) return 0; r = rec(p); q = rec(p + 1); return !r->p.after && !q->p.before && r->p.left == q->p.left && r->p.right == q->p.right; }
static u16 number_in(Rec FAR *r)                /* 3. and a tab, of a list that does not begin with 1: how long */
{
    const u8 FAR *t = TEXT(r); u16 k = 0; if (r->p.list || r->p.first >= 0) return 0; while (k < r->len && k < 10 && t[k] >= '0' && t[k] <= '9') k++; return k && k < 10 && k + 1 < r->len && (t[k] == '.' || t[k] == ')') && t[k + 1] == 9 ? k + 1 : 0;
}
static Look run_look(Rec FAR *r, u16 k) { return RUNS(r)[k].l; }
static u8 is_row(u16 p) { Rec FAR *r = rec(p); u16 k; u8 n = 0; if (r->p.list || r->p.style || !r->p.ntabs || number_in(r)) return 0; for (k = 0; k < r->len; k++) if (TEXT(r)[k] == 9 && n < 40) n++; return n && (n <= r->p.ntabs || r->p.ntabs == TABS) ? n : 0; }
static u8 ends_with_tab(u16 p) { Rec FAR *r = rec(p); return r->p.ntabs == 1 && r->len && TEXT(r)[r->len - 1] == 9; }
static u16 table(u16 p, u8 *cells)              /* how many rows begin there; 0: none */
{
    u16 n = 1, k; u8 c = is_row(p), d; Rec FAR *r; Look l; if (!c) return 0; r = rec(p); for (k = 0; k < r->nr; k++) { l = run_look(r, k); if (!(FLAGS(l) & BOLD)) break; } d = k == r->nr;
    while (goes_on(p + n - 1) && (k = is_row(p + n)) != 0 && !fmemcmp(&rec(p)->p.ntabs, &rec(p + n)->p.ntabs, 1 + 2 * TABS)) { if (k > c) c = (u8)k; n++; } for (k = 0; c == 1 && k < n && ends_with_tab(p + k); k++) ; *cells = c == 1 && k == n ? 1 : c + 1; return n > 1 || d ? n : 0;
}
static struct { u8 kind, delim; u32 num; } list_[16];           /* the item before, that deep: two lists together need different marks */
static struct { u16 width; i16 left; } in_[14]; static u8 nin, was_q[14], was_n;       /* what is around a paragraph: width 0 a quote, else an item, how wide its mark is and how far in it puts the text */
static void before(u8 empty) { u8 i, n = nin; if (empty) while (n && in_[n - 1].width) n--; for (i = 0; i < n; i++) { u16 k = in_[i].width; if (!k) { putch_('>'); if (!empty || i + 1 < n) putch_(' '); } else while (k--) putch_(' '); } }
static void inside(const Props *p, u8 item)     /* as many of those as its margins allow: what is farther in than an item is a part of it */
{
    u8 k, q, r = 0, best = 0, rest; i16 l = 0, at_ = 0; q = p->right <= 0 || p->left < p->right ? 0 : p->right % QUOTE ? 1 : (u8)MIN(p->right / QUOTE, 9); rest = q; was_n = nin; for (k = 0; k < nin; k++) was_q[k] = !in_[k].width;
    for (k = 0; ; k++) { i16 v = l + (q - r) * QUOTE; if (r <= q && (item ? v < p->left : v <= p->left)) { best = k; rest = q - r; at_ = v; } if (k == nin) break; l += in_[k].left; if (!in_[k].width) r++; }
    nin = best; for (; rest && nin < 13; rest--) { list_[nin].kind = list_[nin + 1].kind = 0; in_[nin].width = 0; in_[nin++].left = QUOTE; } if (item && nin == 14) nin = 13; if (item) { in_[nin].left = p->left - at_; in_[nin].width = 0; }
}
static u8 mark_for(u8 kind, u32 num, u8 delim)  /* what goes after the number: such that no other list is gone on with */
{
    u8 k = nin; if (kind == NUMBER && list_[k].kind == NUMBER) { u8 next = num == list_[k].num + 1; if (!delim) delim = next ? list_[k].delim : list_[k].delim == '.' ? ')' : '.'; else if (!next && delim == list_[k].delim) delim = delim == '.' ? ')' : '.'; }
    if (!delim) delim = '.'; list_[k].kind = kind; list_[k].num = num; list_[k].delim = delim; list_[k + 1].kind = 0; return delim;
}
static void line_between(void) { u8 n = nin, i; for (i = 0; i < nin && i < was_n && was_q[i] == !in_[i].width; i++) ; nin = i; before(1); nin = n; puts_("\r\n"); }
static void o_out(void) { u16 i; for (i = 0; i < on_; i++) if (O[i] == '\n') { puts_("\r\n"); before(i + 1 < on_ && O[i + 1] == '\n'); } else utf_put(O[i]); }
static u8 is_across(Rec FAR *r) { u16 i = number_in(r); if (i) i++; if (r->p.align != CENTRE || r->len < i + 3 || r->p.style) return 0; for (; i < r->len; i++) if (TEXT(r)[i] != 151) return 0; return 1; }
void md_write(void)
{
    u16 p, n, k, i, a; u8 any = 0, tight = 0, hollow = 0, list, cells, c, w_;      /* hollow: an item without text, and what comes next belongs to it */
    Rec FAR *r; Props P; Look look; char s[12]; room(); defs_n = 0; which_fonts(); out_file(); nin = 0; list_[0].kind = 0;
    has_defs = 0; r = rec(doc.count - 1); if (r->nr && r->len > 4 && TEXT(r)[0] == '[') { look = run_look(r, 0); if (COLOUR(look) && colours[COLOUR(look)] == GREY) for (i = 1; i + 1 < r->len && !has_defs; i++) has_defs = TEXT(r)[i] == ']' && TEXT(r)[i + 1] == ':'; }
    for (p = 0; p < doc.count; p += n) {
        if (working(p / 64, doc.count / 64 + 1)) fail(E_STOP); n = 1; r = rec(p); fmemcpy(&P, &r->p, sizeof P);
        if (is_code(p)) {
            u16 big = 2, run; u8 full_ = 0, front, tag; while (goes_on(p + n - 1) && is_code(p + n)) n++; for (k = 0; k < n; k++) { r = rec(p + k); if (r->len) full_ = 1; for (i = run = 0; i < r->len; i++) if (TEXT(r)[i] == '`') { run++; big = MAX(big, run); } else run = 0; } if (!full_) continue;
            r = rec(p); front = !p && n > 1 && r->len == 3 && !fmemcmp(TEXT(r), "---", 3); if (front) { r = rec(n - 1); front = r->len == 3 && (!fmemcmp(TEXT(r), "---", 3) || !fmemcmp(TEXT(r), "...", 3)); r = rec(p); } look = r->nr ? run_look(r, 0) : 0; tag = COLOUR(look) && colours[COLOUR(look)] == GREY;
            inside(&P, 0); list_[nin].kind = 0; if (any && !(tight && nin)) line_between(); hollow = 0; before(0); if (!front) { for (i = 0; i <= big; i++) putch_('`'); if (!tag) { puts_("\r\n"); before(!r->len); } }
            for (k = 0; k < n; k++) { r = rec(p + k); if (k) before(!r->len); for (i = 0; i < r->len; i++) if (TEXT(r)[i] == NEWLINE) { puts_("\r\n"); before(0); } else utf_put(TEXT(r)[i]); puts_("\r\n"); } if (!front) { before(0); for (i = 0; i <= big; i++) putch_('`'); puts_("\r\n"); } any = 1; tight = nin != 0; continue;
        }
        if ((n = table(p, &cells)) != 0) {
            inside(&P, 0); list_[nin].kind = 0; if (any && !(hollow && nin)) line_between(); hollow = 0; for (k = 0; k < n; k++) {
                r = rec(p + k); before(0); putch_('|'); for (i = a = 0, c = 0; c < cells; i++) if (i >= r->len || TEXT(r)[i] == 9) { if (a < i) { putch_(' '); text_in(r, a, i, IN_CELL, k ? 0 : BOLD); o_out(); } puts_(" |"); c++; a = i + 1; if (i >= r->len) i = r->len; } puts_("\r\n");
                if (!k) { before(0); putch_('|'); for (c = 0; c < cells; c++) { u8 al = c && c <= P.ntabs ? (u8)(P.tab[c - 1] >> 14) : LEFT; puts_(al == CENTRE ? " :---: |" : al == RIGHT ? " ---: |" : " --- |"); } puts_("\r\n"); }
            } any = 1; tight = 0; continue;
        } n = 1; r = rec(p);
        a = number_in(r); list = P.list || a; if (!list) { for (i = 0; i < r->len && blank(TEXT(r)[i]); i++) ; if (i == r->len) continue; }
        inside(&P, list); if (!list) list_[nin].kind = 0; if (tight && nin == was_n && list) { for (i = a + (a != 0); i < r->len && blank(TEXT(r)[i]); i++) ; if (i >= r->len || (P.list != BULLET && (a || number_of(p) != 1))) tight = 0; r = rec(p); }        /* such an item does not end the paragraph before it */
        if (any && !(tight && list) && !(hollow && nin)) line_between(); before(0); hollow = 0;
        if (list) { if (P.list == BULLET) { strcpy(s, "- "); mark_for(BULLET, 0, 0); } else if (P.list) { w_ = marker(p, s); s[w_ - 1] = mark_for(NUMBER, number_of(p), 0); s[w_] = ' '; s[w_ + 1] = 0; r = rec(p); } else { u32 v = 0; fmemcpy(s, TEXT(r), a); for (i = 0; i + 1 < a; i++) v = v * 10 + (s[i] - '0'); s[a - 1] = mark_for(NUMBER, v, s[a - 1]); s[a] = ' '; s[a + 1] = 0; a++; } in_[nin++].width = (u16)strlen(s); }
        if (is_across(r)) { if (list) puts_(s); puts_(list || !p ? "***" : "---"); }
        else {
            text_in(r, a, r->len, P.style ? IN_HEAD : 0, P.style ? BOLD : 0); if (list) { if (!on_) { s[strlen(s) - 1] = 0; hollow = 1; } puts_(s); }
            if (P.style && on_) { u8 z, h = P.style == TITLE ? 1 : P.style; look = r->nr ? run_look(r, 0) : 0; z = r->nr ? SIZE(look) : 24; if (P.style == HEAD3 && z < 24) h = z >= 22 ? 4 : z >= 20 ? 5 : 6; while (h--) putch_('#'); putch_(' '); } o_out();
        }
        puts_("\r\n"); any = 1; tight = nin && !P.after;
    }
    out_flush();
}
u8 md_fits(void)                                /* nothing would be lost */
{
    u16 p, k; Rec FAR *r; Look l; u32 c; u8 f; which_fonts(); if (page.head[0] || page.foot[0]) return 0;
    for (p = 0; p < doc.count; p++) {
        r = rec(p); if ((r->p.align != LEFT && r->p.style != TITLE && !is_across(r)) || r->p.line != 240 || r->p.flags & PAGE_BEFORE) return 0; f = is_row(p) != 0;
        for (k = 0; k < r->nr; k++) { l = RUNS(r)[k].l; c = COLOUR(l) ? colours[COLOUR(l)] : 0; if (c && c != GREY && c != BLUE) return 0; if (fixed_font(l) || r->p.style) continue; if (FONT(l) != FONT(plain_look) || (SIZE(l) != SIZE(plain_look) && !f)) return 0; }
    } return 1;
}
