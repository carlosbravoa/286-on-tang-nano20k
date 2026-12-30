/* rtf.c - RTF, also for the clipboard; plain text; the documents of Write.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "text.h"
#include "lay.h"
#include "file.h"

/* ---- reading.  What a { finds is there again after its } ---- */
enum { TO_TEXT, TO_NOWHERE, TO_FONTS, TO_COLOURS, TO_STYLES, TO_LINE, TO_MARK, TO_FIELD };
typedef struct { Look l; Props p; u8 to, uc; } State;
#define DEEP 60
#define RFONTS 200
typedef struct { u16 id; u8 ours, symbol; } RFont;
static State FAR *stack; static State st; static u8 deep; static RFont FAR *rfont; static u16 nrfont, rf; static u8 ncol, rgb[3], colour_no[COLOURS + 1];
static u8 kind_of[64]; static u8 any, skip_, whole_, bul; static u16 deff, styl; static char word_[34]; static char name_[34]; static u8 namen; static char *line_; static u8 part_; static u16 cells[TABS]; static u8 ncells, celln;
static u8 our_font(u16 id) { u16 i; for (i = 0; i < nrfont; i++) if (rfont[i].id == id) return rfont[i].ours; return FONT(plain_look); }
static u8 line_look;
static void line_ch(u8 c) { u16 n = (u16)strlen(line_); if (n < 80) { if (c == '&' && n < 79) line_[n++] = '&'; line_[n] = (char)c; line_[n + 1] = 0; } }
static void line_code(char c) { u16 n = (u16)strlen(line_); if (n < 79) { line_[n] = '&'; line_[n + 1] = c; line_[n + 2] = 0; } }
static u8 tb[64]; static u8 tn;                 /* text that waits: b_text is quicker with more */
static void flush(void) { if (tn) { b_text(tb, tn, st.l); tn = 0; } }
static void ch(u8 c)
{
    if (skip_) { skip_--; return; } if (!c) return;
    switch (st.to) {
    case TO_TEXT: tb[tn++] = c; if (tn == sizeof tb) flush(); any = 1; break;
    case TO_LINE: if (!line_look) { if (st.p.align == CENTRE) line_code('c'); else if (st.p.align == RIGHT) line_code('r'); line_look = 1; } if (c == 9) head_tab(line_); else { if (part_ && line_[0]) line_ch(' '); part_ = 0; line_ch(c == NEWLINE ? ' ' : c); } break;
    case TO_FONTS: case TO_STYLES:
        if (c == ';') { name_[namen] = 0; if (st.to == TO_FONTS) { if (nrfont < RFONTS && namen) { RFont f; f.id = rf; f.ours = font_of(name_); f.symbol = 0; fmemcpy(rfont + nrfont++, &f, sizeof f); } }
            else if (styl < 64 && lower[(u8)name_[0]] == 'h' && !strncmp(name_ + 1, "eading ", 7) && name_[8] >= '1' && name_[8] <= '3' && !name_[9]) kind_of[styl] = HEAD1 + name_[8] - '1'; else if (styl < 64 && !strcmp(name_ + 1, "itle") && lower[(u8)name_[0]] == 't') kind_of[styl] = TITLE; namen = 0; }
        else if (namen < 31 && (namen || c != ' ')) name_[namen++] = (char)c; break;
    case TO_COLOURS: if (c == ';') { if (ncol <= COLOURS) colour_no[ncol++] = any ? colour_of(rgb[0] | (u32)rgb[1] << 8 | (u32)rgb[2] << 16) : 0; any = 0; rgb[0] = rgb[1] = rgb[2] = 0; } break;
    case TO_MARK: if (!bul && c != 9 && c != ' ') bul = (c >= '0' && c <= '9') || (is_letter(c) && c != 'o') ? NUMBER : BULLET; break;
    case TO_FIELD: if (c > 32) { if (namen < 30) name_[namen++] = (char)c; } else if (namen) name_[30] = 1; if (line_ && namen >= 4 && !name_[30]) { name_[namen] = 0; if (!strcmp(name_, "PAGE")) name_[31] = 'p'; else if (!strcmp(name_, "NUMPAGES")) name_[31] = 'n'; else name_[31] = 0; } break;
    }
}
static void para(void) { Props p = st.p; flush(); if (bul && !p.list) { p.list = bul; } b_para(&p, st.l); st.p.flags &= ~PAGE_BEFORE; any = 0; bul = 0; if (full) fail(E_MEMORY); }
enum { W_NONE, W_CH, W_DEST, W_FLAG, W_ALIGN, W_LEN, W_SKIP, W_PAGE, W_OTHER };
enum { D_PAR, D_PARD, D_PLAIN, D_F, D_FS, D_CF, D_U, D_UC, D_TX, D_TQC, D_TQR, D_SL, D_BIN, D_DEFF, D_RED, D_GREEN, D_BLUE, D_S, D_PB, D_ROW, D_CELL, D_TROWD, D_CELLX, D_LEVEL, D_PNB, D_PNN, D_KEEP, D_PAGEBB, D_OUTL, D_CHPGN, D_TABLE, D_NOSUP, D_RESULT, D_FIELD, D_LANDS, D_SECT };
typedef struct { char w[18]; u8 how, v; } Word;
static const Word words[] = {
    { "par", W_OTHER, D_PAR }, { "pard", W_OTHER, D_PARD }, { "plain", W_OTHER, D_PLAIN }, { "f", W_OTHER, D_F }, { "fs", W_OTHER, D_FS }, { "cf", W_OTHER, D_CF }, { "u", W_OTHER, D_U }, { "uc", W_OTHER, D_UC }, { "tab", W_CH, 9 }, { "line", W_CH, NEWLINE },
    { "b", W_FLAG, BOLD }, { "i", W_FLAG, ITALIC }, { "ul", W_FLAG, UNDER }, { "ulnone", W_FLAG, 128 | UNDER }, { "ulw", W_FLAG, UNDER }, { "uldb", W_FLAG, UNDER }, { "uld", W_FLAG, UNDER }, { "strike", W_FLAG, STRIKE }, { "super", W_FLAG, SUPER }, { "sub", W_FLAG, SUB }, { "up", W_FLAG, SUPER }, { "dn", W_FLAG, SUB }, { "nosupersub", W_OTHER, D_NOSUP },
    { "ql", W_ALIGN, LEFT }, { "qc", W_ALIGN, CENTRE }, { "qr", W_ALIGN, RIGHT }, { "qj", W_ALIGN, JUSTIFY }, { "li", W_LEN, 0 }, { "ri", W_LEN, 1 }, { "fi", W_LEN, 2 }, { "sb", W_LEN, 3 }, { "sa", W_LEN, 4 }, { "sl", W_OTHER, D_SL }, { "tx", W_OTHER, D_TX }, { "tqc", W_OTHER, D_TQC }, { "tqr", W_OTHER, D_TQR }, { "tqdec", W_OTHER, D_TQR },
    { "page", W_OTHER, D_PB }, { "pagebb", W_OTHER, D_PAGEBB }, { "keepn", W_OTHER, D_KEEP }, { "sect", W_OTHER, D_SECT }, { "s", W_OTHER, D_S }, { "outlinelevel", W_OTHER, D_OUTL }, { "ilvl", W_OTHER, D_LEVEL }, { "pnlvlblt", W_OTHER, D_PNB }, { "pnlvlbody", W_OTHER, D_PNN }, { "intbl", W_OTHER, D_TABLE }, { "row", W_OTHER, D_ROW }, { "cell", W_OTHER, D_CELL }, { "trowd", W_OTHER, D_TROWD }, { "cellx", W_OTHER, D_CELLX }, { "nestcell", W_OTHER, D_CELL },
    { "emdash", W_CH, 151 }, { "endash", W_CH, 150 }, { "lquote", W_CH, 145 }, { "rquote", W_CH, 146 }, { "ldblquote", W_CH, 147 }, { "rdblquote", W_CH, 148 }, { "bullet", W_CH, 149 }, { "emspace", W_CH, 32 }, { "enspace", W_CH, 32 }, { "chpgn", W_OTHER, D_CHPGN }, { "bin", W_OTHER, D_BIN },
    { "fonttbl", W_DEST, TO_FONTS }, { "colortbl", W_DEST, TO_COLOURS }, { "stylesheet", W_DEST, TO_STYLES }, { "info", W_DEST, TO_NOWHERE }, { "listtable", W_DEST, TO_NOWHERE }, { "listoverridetable", W_DEST, TO_NOWHERE }, { "pict", W_SKIP, L_PICTURE }, { "object", W_SKIP, L_OTHER }, { "footnote", W_SKIP, L_OTHER }, { "annotation", W_SKIP, L_OTHER }, { "shppict", W_SKIP, L_PICTURE }, { "nonshppict", W_SKIP, L_PICTURE }, { "shp", W_SKIP, L_PICTURE }, { "do", W_SKIP, L_PICTURE },
    { "pntext", W_DEST, TO_MARK }, { "listtext", W_DEST, TO_MARK }, { "header", W_DEST, TO_LINE }, { "headerr", W_DEST, TO_LINE }, { "footer", W_DEST, TO_LINE | 128 }, { "footerr", W_DEST, TO_LINE | 128 }, { "headerf", W_DEST, TO_NOWHERE }, { "headerl", W_DEST, TO_NOWHERE }, { "footerf", W_DEST, TO_NOWHERE }, { "footerl", W_DEST, TO_NOWHERE }, { "fldinst", W_DEST, TO_FIELD }, { "fldrslt", W_OTHER, D_RESULT }, { "field", W_OTHER, D_FIELD },
    { "falt", W_DEST, TO_NOWHERE }, { "panose", W_DEST, TO_NOWHERE }, { "themedata", W_DEST, TO_NOWHERE }, { "deff", W_OTHER, D_DEFF }, { "red", W_OTHER, D_RED }, { "green", W_OTHER, D_GREEN }, { "blue", W_OTHER, D_BLUE }, { "paperw", W_PAGE, 0 }, { "paperh", W_PAGE, 1 }, { "margl", W_PAGE, 2 }, { "margr", W_PAGE, 3 }, { "margt", W_PAGE, 4 }, { "margb", W_PAGE, 5 }, { "", 0, 0 } };
static u8 first_[128], tq;                      /* where the words with that letter are */
static u8 next_[sizeof words / sizeof words[0]];
static void control(i32 v, u8 has, u8 star)
{
    const Word *w_ = words; u8 i, c = (u8)word_[0] & 127; i16 n = (i16)(v > 32000 ? 32000 : v < -32000 ? -32000 : v); for (i = first_[c]; i != 255; i = next_[i]) if (!strcmp(words[i].w, word_)) break; if (i == 255) { if (star) st.to = TO_NOWHERE; return; } w_ += i;
    if (skip_ && w_->how != W_DEST && w_->how != W_SKIP) { skip_--; return; } if (st.to == TO_NOWHERE && !(w_->how == W_OTHER && w_->v == D_BIN)) return;
    switch (w_->how) {
    case W_CH: ch(w_->v); break;
    case W_DEST: flush(); st.to = w_->v & 127; if (st.to == TO_LINE) { if (!whole_) { st.to = TO_NOWHERE; break; } line_ = w_->v & 128 ? page.foot : page.head; line_[0] = 0; line_look = part_ = 0; } if (st.to == TO_COLOURS) { ncol = 0; any = 0; } if (st.to == TO_FIELD) memset(name_, 0, sizeof name_); namen = 0; break;
    case W_SKIP: lost |= w_->v; st.to = TO_NOWHERE; break;
    case W_FLAG: flush(); if (w_->v & 128 || (has && !v)) FLAGS(st.l) &= ~(w_->v & 127); else { if (w_->v & (SUPER | SUB)) FLAGS(st.l) &= ~(SUPER | SUB); FLAGS(st.l) |= w_->v; } break;
    case W_ALIGN: st.p.align = w_->v; break;
    case W_LEN: if (w_->v < 3) (&st.p.left)[w_->v] = n; else (&st.p.before)[w_->v - 3] = n < 0 ? 0 : n; break;
    case W_PAGE: if (whole_ && n > 0) (&page.w)[w_->v] = n; break;
    case W_OTHER: switch (w_->v) {
        case D_PAR: if (st.to == TO_TEXT) para(); else if (st.to == TO_LINE) part_ = 1; break;
        case D_SECT: if (st.to == TO_TEXT) { para(); st.p.flags |= PAGE_BEFORE; } break;
        case D_PB: if (st.to == TO_TEXT) { if (any) para(); st.p.flags |= PAGE_BEFORE; } break;
        case D_PARD: st.p = plain; st.p.flags = 0; tq = 0; break;
        case D_PLAIN: flush(); st.l = LOOK(our_font(deff), 24, 0, 0); break;
        case D_F: flush(); if (st.to == TO_FONTS) rf = (u16)v; else FONT(st.l) = our_font((u16)v); break;
        case D_FS: flush(); SIZE(st.l) = (u8)(v < 2 ? 24 : v > 254 ? 254 : v); break;
        case D_CF: flush(); COLOUR(st.l) = v >= 0 && v < ncol ? colour_no[(u8)v] : 0; break;
        case D_NOSUP: flush(); FLAGS(st.l) &= ~(SUPER | SUB); break;
        case D_U: ch(ansi_of(v < 0 ? (u32)(v + 65536l) : (u32)v)); skip_ = st.uc; break; case D_UC: st.uc = (u8)v; break;
        case D_TQC: tq = CENTRE; break; case D_TQR: tq = RIGHT; break; case D_TX: if (st.p.ntabs < TABS && n > 0 && n < 0x3FFF) st.p.tab[st.p.ntabs++] = n | (u16)tq << 14; tq = 0; break;
        case D_SL: st.p.line = n >= 120 && n <= 1440 ? n : 240; break;
        case D_KEEP: st.p.flags |= KEEP_NEXT; break; case D_PAGEBB: st.p.flags |= PAGE_BEFORE; break; case D_LEVEL: st.p.level = (u8)(v < 0 ? 0 : v > 3 ? 3 : v); break;
        case D_PNB: st.p.list = BULLET; st.to = TO_NOWHERE; break; case D_PNN: st.p.list = NUMBER; st.to = TO_NOWHERE; break;
        case D_S: if (st.to == TO_STYLES) styl = (u16)v; else st.p.style = v >= 0 && v < 64 ? kind_of[(u8)v] : NORMAL; break; case D_OUTL: if (v >= 0 && v < 3 && !st.p.style) st.p.style = HEAD1 + (u8)v; break;
        case D_DEFF: deff = (u16)v; break; case D_RED: rgb[0] = (u8)v; any = 1; break; case D_GREEN: rgb[1] = (u8)v; any = 1; break; case D_BLUE: rgb[2] = (u8)v; any = 1; break;
        case D_BIN: for (; v > 0; v--) if (GETC() < 0) break; break; case D_CHPGN: if (st.to == TO_LINE) { ch(0); if (!line_look) { ch(' '); line_[strlen(line_) - 1] = 0; } line_code('p'); } break;
        case D_FIELD: name_[31] = 0; break; case D_RESULT: if (line_ && st.to == TO_LINE && name_[31]) { if (!line_look) { ch(' '); line_[strlen(line_) - 1] = 0; } line_code(name_[31]); name_[31] = 0; st.to = TO_NOWHERE; } break;
        case D_TABLE: if (st.to == TO_TEXT) lost |= L_TABLE; break; case D_TROWD: ncells = celln = 0; break; case D_CELLX: if (ncells < TABS && n > 0 && n < 0x3FFF) cells[ncells++] = n; break;
        case D_CELL: ch(9); celln++; break; case D_ROW: { Props p = st.p; u8 k; if (tn) tn--; flush(); p.ntabs = 0; for (k = 0; k + 1 < ncells; k++) p.tab[p.ntabs++] = cells[k]; p.left = p.first = 0; p.align = LEFT; b_para(&p, st.l); any = 0; if (full) fail(E_MEMORY); } break;
        } break;
    }
}
static u8 hex(int c) { return (u8)(c <= '9' ? c - '0' : ((c | 32) - 'a' + 10) & 15); }
void rtf_read(Seq *to, u8 whole)
{
    int c, n; u8 star = 0, i; i32 v; u8 neg, has; if (!stack) stack = (State FAR *)mem_big(DEEP * sizeof(State)); if (!rfont) rfont = (RFont FAR *)mem_big(RFONTS * sizeof(RFont)); if (!stack || !rfont) fail(E_MEMORY);
    memset(first_, 255, sizeof first_); for (i = 0; words[i].w[0]; i++) { c = words[i].w[0]; next_[i] = first_[c]; first_[c] = i; }
    memset(kind_of, 0, sizeof kind_of); nrfont = 0; ncol = 0; deep = 0; skip_ = 0; tn = 0; any = 0; bul = 0; line_ = NULL; deff = 0; whole_ = whole; ncells = 0; st.l = LOOK(FONT(plain_look), 24, 0, 0); st.p = plain; st.p.flags = 0; st.to = TO_TEXT; st.uc = 1; b_begin(to);
    if (whole) { page.w = 12240; page.h = 15840; page.left = page.right = 1800; page.top = page.bottom = 1440; page.head[0] = page.foot[0] = 0; }
    while ((c = GETC()) >= 0) {
        if (c == '{') { flush(); if (deep < DEEP) fmemcpy(stack + deep, &st, sizeof st); if (deep < 250) deep++; skip_ = 0; continue; }
        if (c == '}') { flush(); if (st.to == TO_FONTS && namen) ch(';'); if (!deep) break; deep--; if (deep < DEEP) { u8 l = st.to == TO_NOWHERE && st.p.list && !tn ? st.p.list : 0; fmemcpy(&st, stack + deep, sizeof st); if (l) st.p.list = l; } skip_ = 0; if (!deep) break; continue; }
        if (c != '\\') { if (c >= 32 || c == 9) { if (st.to != TO_NOWHERE) ch((u8)c); } continue; }
        c = GETC(); if (c < 0) break;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {
            if (c == '\'') { n = GETC(); c = GETC(); if (st.to != TO_NOWHERE) ch((u8)(hex(n) << 4 | hex(c))); } else if (c == '*') { star = 1; continue; } else if (c == '~') ch(160); else if (c == '_') ch('-'); else if (c == '\\' || c == '{' || c == '}') { if (st.to != TO_NOWHERE) ch((u8)c); } else if (c == 13 || c == 10) { if (st.to == TO_TEXT) para(); } star = 0; continue;
        }
        for (i = 0; (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); c = GETC()) if (i < 33) word_[i++] = (char)c; word_[i] = 0; v = 0; neg = has = 0; if (c == '-') { neg = 1; c = GETC(); } for (; c >= '0' && c <= '9'; c = GETC()) { v = v * 10 + (c - '0'); has = 1; } if (neg) v = -v; if (c != 32 && c >= 0) in_p--;
        control(v, has, star); star = 0;
    }
    flush(); if (any || !whole || !to->count) b_para(&st.p, st.l); b_end(); if (full) fail(E_MEMORY);
    if (whole && (page.w < 2880 || page.h < 2880 || page.left + page.right + 1440u > page.w || page.top + page.bottom + 1440u > page.h)) { page.w = 11906; page.h = 16838; page.left = page.right = page.top = page.bottom = 1440; }
}

/* ---- writing ---- */
static void num(const char *s, i16 v) { puts_(s); putn(v); }
static Look wl; static Props wp; static u8 wany;
static const char hexd[] = "0123456789abcdef";
static void ch_out(const u8 FAR *s, u16 n)
{
    for (; n; n--, s++) { u8 c = *s; if (c == '\\' || c == '{' || c == '}') { putch_('\\'); putch_(c); } else if (c == 9) puts_("\\tab "); else if (c == NEWLINE) puts_("\\line "); else if (c < 128) { if (c >= 32) putch_(c); } else { puts_("\\'"); putch_(hexd[c >> 4]); putch_(hexd[c & 15]); } }
}
static void look_to(Look l)
{
    static const struct { u8 f; char on[8], off[14]; } t[4] = { { BOLD, "\\b", "\\b0" }, { ITALIC, "\\i", "\\i0" }, { UNDER, "\\ul", "\\ulnone" }, { STRIKE, "\\strike", "\\strike0" } }; u8 i, a = FLAGS(l), b = FLAGS(wl); if (l == wl && wany) return;
    if (!wany || FONT(l) != FONT(wl)) num("\\f", FONT(l)); if (!wany || SIZE(l) != SIZE(wl)) num("\\fs", SIZE(l)); if (!wany || COLOUR(l) != COLOUR(wl)) num("\\cf", COLOUR(l)); for (i = 0; i < 4; i++) if ((a ^ b) & t[i].f || !wany) puts_(a & t[i].f ? t[i].on : t[i].off);
    if ((a ^ b) & (SUPER | SUB) || !wany) puts_(a & SUPER ? "\\super" : a & SUB ? "\\sub" : "\\nosupersub"); putch_(' '); wl = l; wany = 1;
}
static void props_out(const Props FAR *r, u16 p)
{
    Props q; u8 i; fmemcpy(&q, r, sizeof q); if (q.list != NUMBER && wany == 1 && !memcmp(&q, &wp, sizeof q)) goto mark; puts_("\\pard"); if (q.style) { num("\\s", q.style); if (q.style < TITLE) num("\\outlinelevel", q.style - 1); } if (q.flags & KEEP_NEXT) puts_("\\keepn"); if (q.flags & PAGE_BEFORE) puts_("\\pagebb");
    if (q.left) num("\\li", q.left); if (q.right) num("\\ri", q.right); if (q.first) num("\\fi", q.first); if (q.before || q.style) num("\\sb", q.before); if (q.after || q.style) num("\\sa", q.after); if (q.line != 240) { num("\\sl", q.line); puts_("\\slmult1"); }
    if (q.level) num("\\ilvl", q.level); if (q.list == BULLET) puts_("{\\*\\pn\\pnlvlblt\\pnf0\\pnindent360{\\pntxtb\\'95}}"); if (q.list == NUMBER) puts_("{\\*\\pn\\pnlvlbody\\pnstart1\\pndec\\pnindent360{\\pntxta .}}");
    puts_(q.align == LEFT ? "\\ql" : q.align == CENTRE ? "\\qc" : q.align == RIGHT ? "\\qr" : "\\qj"); for (i = 0; i < q.ntabs; i++) { if (q.tab[i] >> 14 == CENTRE) puts_("\\tqc"); if (q.tab[i] >> 14 == RIGHT) puts_("\\tqr"); num("\\tx", q.tab[i] & 0x3FFF); }
    putch_(' '); wp = q;
mark: if (q.list) { char s[8]; u8 n = marker(p, s); puts_("{\\pntext "); ch_out((u8 FAR *)s, n); puts_("\\tab}"); }
}
static void line_out(const char *s, const char *what)
{
    u8 at = 0; if (!*s) return; puts_("{"); puts_(what); num("\\pard\\tqc\\tx", TEXT_W() / 2); num("\\tqr\\tx", TEXT_W()); num("\\plain\\f", FONT(plain_look)); num("\\fs", SIZE(plain_look)); putch_(' ');
    for (; *s; s++) {
        if (*s != '&' || !s[1]) { ch_out((const u8 FAR *)s, 1); continue; } s++;
        switch (*s) { case 'l': break; case 'c': if (!at) { puts_("\\tab "); at = 1; } break; case 'r': for (; at < 2; at++) puts_("\\tab "); break; case 'p': puts_("\\chpgn "); break; case 'n': puts_("{\\field{\\*\\fldinst NUMPAGES}{\\fldrslt 1}}"); break; case '&': putch_('&'); break; default: putch_('&'); ch_out((const u8 FAR *)s, 1); }
    }
    puts_("\\par}\r\n");
}
void rtf_write(Pos a, Pos b, u8 whole)
{
    u16 p, k, i, x, y; u8 f; Rec FAR *r; Run FAR *q; static const char *const names[4] = { "heading 1", "heading 2", "heading 3", "Title" };
    out_file(); num("{\\rtf1\\ansi\\ansicpg1252\\uc1\\deff", FONT(plain_look)); puts_("{\\fonttbl"); for (f = 0; f < nfonts; f++) { num("{\\f", f); puts_(!strcmp(fonts[f], "Symbol") || !strcmp(fonts[f], "Wingdings") ? "\\fnil\\fcharset2 " : "\\fnil\\fcharset0 "); ch_out((u8 FAR *)fonts[f], (u16)strlen(fonts[f])); puts_(";}"); } puts_("}\r\n{\\colortbl;");
    for (f = 1; f < ncolours; f++) { num("\\red", (u8)colours[f]); num("\\green", (u8)(colours[f] >> 8)); num("\\blue", (u8)(colours[f] >> 16)); putch_(';'); } puts_("}\r\n");
    if (whole) { puts_("{\\stylesheet{Normal;}"); for (f = 0; f < 4; f++) { num("{\\s", f + 1); puts_("\\snext0 "); puts_(names[f]); puts_(";}"); } puts_("}\r\n"); num("\\paperw", page.w); num("\\paperh", page.h); num("\\margl", page.left); num("\\margr", page.right); num("\\margt", page.top); num("\\margb", page.bottom); if (page.w > page.h) puts_("\\landscape"); puts_("\r\n"); line_out(page.head, "\\header"); line_out(page.foot, "\\footer"); }
    wany = 0; for (p = a.p; p <= b.p; p++) {
        if (whole && !(p & 63) && working(p / 64, doc.count / 64 + 1)) fail(E_STOP);
        r = rec(p); props_out(&r->p, p); r = rec(p); q = RUNS(r); x = p == a.p ? a.i : 0; y = p == b.p ? b.i : r->len; for (k = i = 0; k < r->nr && i < y; i += q[k].n, k++) { u16 s = MAX(i, x), e = MIN(i + q[k].n, y); if (e > s) { look_to(q[k].l); ch_out(TEXT(r) + s, e - s); } } if (!r->nr) look_to(r->last); if (FLAGS(wl) & (SUPER | SUB)) { puts_("\\nosupersub"); FLAGS(wl) &= ~(SUPER | SUB); } if (whole || p < b.p) puts_("\\par\r\n");      /* LibreOffice loses text if a paragraph ends raised */
    }
    puts_("}\r\n"); out_flush();
}

/* ---- plain text ---- */
void txt_read(Seq *to)
{
    int c, d; u8 wide = 0, utf8 = 0, bad = 0, b[64], n = 0, last = 0; Props p = plain; Look l = plain_look; u32 seen; u8 many = 0; p.flags = 0; in_file(); c = GETC(); d = GETC();
    if (c == 0xFF && d == 0xFE) wide = 1; else if (c == 0xEF && d == 0xBB) { GETC(); utf8 = 1; }
    else { in_file(); for (seen = 0; seen < 60000ul && (c = GETC()) >= 0; seen++) { if (c >= 0xC2 && c < 0xF5) { u8 k = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; while (k--) { d = GETC(); if (d < 0) break; if ((d & 0xC0) != 0x80) { bad = 1; break; } } if (!bad) many = 1; } else if (c >= 128) bad = 1; if (bad) break; } utf8 = many && !bad; in_file(); }
    b_begin(to);
    while ((c = GETC()) >= 0) {
        if (wide) { d = GETC(); if (d < 0) break; c = d ? ansi_of((u32)(u16)(c | d << 8)) : c >= 128 && c < 160 ? '?' : c; if (!c) continue; } else if (utf8 && c >= 0xC0) { u32 u; u8 k = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; u = c & (63 >> k); while (k--) { d = GETC(); u = u << 6 | (d & 63); } c = ansi_of(u); if (!c) continue; }
        if (c == 13 || c == 10) { if (c == 10 && last == 13) { last = 0; continue; } last = (u8)c; if (n) { b_text(b, n, l); n = 0; } b_para(&p, l); if (full) fail(E_MEMORY); continue; } last = 1; if (c < 32 && c != 9) { if (c == 12) c = 32; else if (c == 26) break; else continue; } b[n++] = (u8)c; if (n == sizeof b) { b_text(b, n, l); n = 0; }
    }
    if (n) b_text(b, n, l); if (last == 1 || !to->count) b_para(&p, l); b_end(); if (full) fail(E_MEMORY);
}
void txt_write(void)
{
    u16 p, i, a; Rec FAR *r; const u8 FAR *t; char s[8]; u8 n; out_file();
    for (p = 0; p < doc.count; p++) { if (!(p & 63) && working(p / 64, doc.count / 64 + 1)) fail(E_STOP); n = marker(p, s); if (n) { put(s, n); putch_(32); } r = rec(p); t = TEXT(r); for (i = a = 0; i <= r->len; i++) if (i == r->len || t[i] == NEWLINE) { put(t + a, i - a); puts_("\r\n"); a = i + 1; } } out_flush();
}

/* ---- Write: the text comes first, then pages of 128 bytes that say how it looks ---- */
typedef struct { u16 pn, pages, k, off; u32 lim; u8 b[128]; } Fkp;
#define WRI 24
static u8 FAR *wri[WRI]; static u16 wri_first;   /* those pages, 256 in each */
static u8 FAR *page_at(u16 n) { n -= wri_first; return wri[n >> 8] + (n & 255) * 128; }
static void wri_free(void) { u8 i; for (i = 0; i < WRI; i++) { if (wri[i]) mem_free(wri[i]); wri[i] = NULL; } }
static u16 le2(const u8 FAR *p) { return p[0] | (u16)p[1] << 8; } static u32 le4(const u8 FAR *p) { return le2(p) | (u32)le2(p + 2) << 16; }
static u16 fod(Fkp *f, u32 at, u8 *to, u16 n)  /* the properties of the character there: how many bytes of them */
{
    u16 off, c; while (at >= f->lim) { if (!f->off || f->k >= f->b[127]) { if (f->off) f->pn++; if (f->pn >= f->pages) { f->lim = 0xFFFFFFFFul; f->off = 1; return 0; } fmemcpy(f->b, page_at(f->pn), 128); f->k = 0; f->off = 1; } f->lim = le4(f->b + 4 + f->k * 6) - 128; f->k++; }
    if (!f->k) return 0; off = le2(f->b + 8 + (f->k - 1) * 6); if (off > 122) return 0; c = f->b[4 + off]; if (c > n) c = n; if (4 + off + 1 + c > 127) return 0; memcpy(to, f->b + 5 + off, c); return c;
}
void wri_read(Seq *to)
{
    static Fkp c_, p_; u8 h[128], ch_[12], pa[80], b[64], n = 0, i, x; u16 k, paras, fntb, ffntb, mac, nf = 0, map[40]; u32 at, size; Look l, m; Props p = plain; int c; u8 FAR *ff; wri_free();
    in_file(); for (k = 0; k < 128; k++) h[k] = (u8)GETC(); size = le4(h + 14) - 128; paras = le2(h + 18); fntb = le2(h + 20); ffntb = le2(h + 28); mac = le2(h + 96); wri_first = (u16)((size + 255) / 128); if (paras < wri_first || mac < ffntb || fntb < paras || ffntb < fntb || size > file_size) fail(E_FORMAT);
    if (mac - wri_first > WRI * 256u) fail(E_MEMORY); file_seek(wri_first * 128ul); for (k = 0; k < mac - wri_first; k += 256) { if (!(ff = (u8 FAR *)mem_big(32768u))) { wri_free(); fail(E_MEMORY); } wri[k >> 8] = ff; fmemset(ff, 0, 32768u); file_read(ff, 32768u); }
    for (; ffntb < mac && nf < 40; ffntb++) {   /* the fonts */
        ff = page_at(ffntb); for (k = ffntb == le2(h + 28) ? 2 : 0; k < 125 && nf < 40; ) { u16 z = le2(ff + k); char nm[34]; if (!z || z == 0xFFFF) break; for (i = 0; i < 32 && i + 1u < z && k + 3 + i < 128; i++) if (!(nm[i] = (char)ff[k + 3 + i])) break; nm[i] = 0; map[nf++] = font_of(nm); k += 2 + z; } if (k < 125 && le2(ff + k) != 0xFFFF) break;
    }
    memset(&c_, 0, sizeof c_); memset(&p_, 0, sizeof p_); c_.pn = wri_first; c_.pages = paras; p_.pn = paras; p_.pages = fntb; b_begin(to); in_file(); for (k = 0; k < 128; k++) GETC(); page.w = 11906; page.h = 16838; page.left = page.right = 1800; page.top = page.bottom = 1440; page.head[0] = page.foot[0] = 0; l = plain_look; p.flags = 0; { u32 cl = 0, pl = 0; u8 pic = 0, seen = 0, pb = 0;
    for (at = 0; at < size; at++) {
        if (at >= cl) { x = (u8)fod(&c_, at, ch_, 12); cl = c_.lim; m = l; i = x > 1 ? ch_[1] : 1; l = LOOK(0, x > 2 ? ch_[2] : 24, (i & 1 && x > 1 ? BOLD : 0) | (i & 2 ? ITALIC : 0), 0); k = (i >> 2) | (x > 4 ? (ch_[4] & 7) << 6 : 0); FONT(l) = k < nf ? (u8)map[k] : FONT(plain_look); if (x > 3 && ch_[3] & 1) FLAGS(l) |= UNDER; if (x > 5 && ch_[5]) FLAGS(l) |= ch_[5] < 128 ? SUPER : SUB; if (SIZE(l) < 8) SIZE(l) = 24; if (n) { b_text(b, n, m); n = 0; } }
        if (at >= pl) { memset(pa, 0, sizeof pa); pa[10] = 240; x = (u8)fod(&p_, at, pa, 78); pl = p_.lim; p = plain; p.flags = pb ? PAGE_BEFORE : 0; pb = 0; p.align = pa[1] & 3; p.right = le2(pa + 4); p.left = le2(pa + 6); p.first = le2(pa + 8); p.line = le2(pa + 10); if (p.line < 120 || p.line > 1440) p.line = 240; for (k = 22; k + 4 <= x && p.ntabs < TABS; k += 4) if (le2(pa + k) && le2(pa + k) < 0x3FFF) p.tab[p.ntabs++] = le2(pa + k) | (pa[k + 2] & 3 ? (u16)RIGHT << 14 : 0); pic = x > 16 && pa[16] & 0x10; seen = x > 16 && pa[16] & 0x0E; if (pic) lost |= L_PICTURE; }
        c = GETC(); if (c < 0) break; if (pic || seen) continue; if (c == 13) continue; if (c == 10) { if (n) { b_text(b, n, l); n = 0; } b_para(&p, l); p.flags = 0; if (full) fail(E_MEMORY); continue; } if (c == 12) { if (at + 1 >= pl) pb = 1; else p.flags |= PAGE_BEFORE; continue; } if (c == 31 || (c < 32 && c != 9)) continue; b[n++] = (u8)c; if (n == sizeof b) { b_text(b, n, l); n = 0; }
    } }
    if (n) { b_text(b, n, l); b_para(&p, l); } if (!to->count) b_para(&p, l); b_end(); wri_free(); if (full) fail(E_MEMORY);
}

/* ---- which of them ---- */
int load(Seq *to)
{
    int e, a, b; e = setjmp(bail); if (e) { seq_free(to); return e; } lost = 0; in_file(); a = GETC(); b = GETC();
    if (a == '{' && b == '\\') { kind_read = AS_RTF; in_file(); rtf_read(to, 1); } else if (a == 'P' && b == 'K' && zip_open()) { kind_read = AS_DOCX; docx_read(to); } else if ((a == 0x31 || a == 0x32) && b == 0xBE) { kind_read = AS_RTF; wri_read(to); lost |= L_WRITE; } else if (a == 0xD0 && b == 0xCF) fail(E_FORMAT); else { kind_read = AS_TXT; txt_read(to); } return E_OK;
}
int save(u8 as)
{
    Pos a, b; int e = setjmp(bail); if (e) return e; a.p = a.i = 0; b.p = doc.count - 1; b.i = len_of(b.p); if (as == AS_RTF) rtf_write(a, b, 1); else if (as == AS_DOCX) docx_write(); else if (as == AS_TXT) txt_write(); else pdf_write(); return E_OK;
}
