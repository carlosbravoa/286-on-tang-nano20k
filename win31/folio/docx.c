/* docx.c - Word's own files, read and written.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A ZIP file with XML in it.  Text, looks, paragraphs, styles, lists, page and what goes above and below it are kept; tables become
   lines with tabs, pictures are left out (lost says so). */
#include "text.h"
#include "lay.h"
#include "file.h"
#define IS(s) (!strcmp(x_name, s))

/* ---- styles, before they are put together: only what each of them says ---- */
enum { S_LEFT = 1, S_RIGHT = 2, S_FIRST = 4, S_BEFORE = 8, S_AFTER = 16, S_LINE = 32, S_ALIGN = 64, S_LIST = 128, S_FLAGS = 256, S_TABS = 512, S_HEAD = 1024 };
typedef struct { char id[28], base[28]; Look mask, look; u16 has; Props p; u16 num; } Style;
#define STYLE_MAX 160
static Style FAR *styles; static u16 nstyle; static Style now_, base_; static u16 normal_;
typedef struct { u16 id; u8 kind[4]; i16 left[4], first[4]; } List;
typedef struct { u16 num, list; } Num;
#define LISTS 100
#define NUMS 250
static List FAR *list; static Num FAR *num; static u16 nlist, nnum;
static char major[32], minor[32];

static u8 on(void) { char *v = x_attr("w:val"); return !v || !(v[0] == '0' || v[0] == 'f' || (v[0] == 'o' && v[1] == 'f') || (v[0] == 'n' && v[1] == 'o')); }
static i16 twips(const char *name, i16 other) { char *v = x_attr(name); i32 k; if (!v) return other; k = to_num(v); return (i16)(k > 30000 ? 30000 : k < -30000 ? -30000 : k); }
static void bits(Style *s, u8 b, u8 yes) { FLAGS(s->mask) |= b; if (yes) FLAGS(s->look) |= b; else FLAGS(s->look) &= ~b; }
static void look_in(Style *s)                   /* w:rPr is open */
{
    u8 k; char *v; while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:rPr")) return; continue; } if (k != X_OPEN) continue;
        if (IS("w:b")) bits(s, BOLD, on()); else if (IS("w:i")) bits(s, ITALIC, on()); else if (IS("w:u")) bits(s, UNDER, on()); else if (IS("w:strike") || IS("w:dstrike")) bits(s, STRIKE, on());
        else if (IS("w:sz")) { if ((v = x_attr("w:val")) != NULL) { i32 z = to_num(v); SIZE(s->mask) = 255; SIZE(s->look) = (u8)(z < 2 ? 2 : z > 254 ? 254 : z); } }
        else if (IS("w:color")) { if ((v = x_attr("w:val")) != NULL) { COLOUR(s->mask) = 255; COLOUR(s->look) = v[0] == 'a' && v[1] == 'u' ? 0 : colour_of(hex_colour(v)); } }
        else if (IS("w:vertAlign")) { v = x_attr("w:val"); if (v) { bits(s, SUPER, !strcmp(v, "superscript")); bits(s, SUB, !strcmp(v, "subscript")); } }
        else if (IS("w:rFonts")) {
            const char *f = NULL; if ((v = x_attr("w:asciiTheme")) != NULL) f = strstr(v, "major") ? major : minor; if (!f || !*f) f = x_attr("w:ascii"); if (f && *f) { FONT(s->mask) = 255; FONT(s->look) = font_of(f); }
        } else if (IS("w:rPrChange")) x_skip();
    }
}
static void para_in(Style *s)                   /* w:pPr is open */
{
    u8 k; char *v; Style mark; while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:pPr")) return; continue; } if (k != X_OPEN) continue;
        if (IS("w:jc")) { v = x_attr("w:val"); s->has |= S_ALIGN; s->p.align = !v ? LEFT : !strcmp(v, "center") ? CENTRE : !strcmp(v, "right") || !strcmp(v, "end") ? RIGHT : !strcmp(v, "both") || !strcmp(v, "distribute") ? JUSTIFY : LEFT; }
        else if (IS("w:ind")) {
            if (x_attr("w:left")) { s->has |= S_LEFT; s->p.left = twips("w:left", 0); } else if (x_attr("w:start")) { s->has |= S_LEFT; s->p.left = twips("w:start", 0); }
            if (x_attr("w:right")) { s->has |= S_RIGHT; s->p.right = twips("w:right", 0); } else if (x_attr("w:end")) { s->has |= S_RIGHT; s->p.right = twips("w:end", 0); }
            if (x_attr("w:firstLine")) { s->has |= S_FIRST; s->p.first = twips("w:firstLine", 0); } if (x_attr("w:hanging")) { s->has |= S_FIRST; s->p.first = -twips("w:hanging", 0); }
        } else if (IS("w:spacing")) {
            if (x_attr("w:before")) { s->has |= S_BEFORE; s->p.before = MAX(0, twips("w:before", 0)); } if (x_attr("w:after")) { s->has |= S_AFTER; s->p.after = MAX(0, twips("w:after", 0)); }
            if (x_attr("w:line") && !((v = x_attr("w:lineRule")) != NULL && strcmp(v, "auto"))) { s->has |= S_LINE; s->p.line = twips("w:line", 240); if (s->p.line < 120 || s->p.line > 1440) s->p.line = 240; }
        } else if (IS("w:pageBreakBefore")) { s->has |= S_FLAGS; if (on()) s->p.flags |= PAGE_BEFORE; } else if (IS("w:keepNext")) { s->has |= S_FLAGS; if (on()) s->p.flags |= KEEP_NEXT; }
        else if (IS("w:ilvl")) { if ((v = x_attr("w:val")) != NULL) s->p.level = (u8)to_num(v); } else if (IS("w:numId")) { if ((v = x_attr("w:val")) != NULL) { s->has |= S_LIST; s->num = (u16)to_num(v); } }
        else if (IS("w:tab")) {
            v = x_attr("w:val"); if (v && strcmp(v, "clear") && strcmp(v, "bar") && strcmp(v, "num")) { u8 t = !strcmp(v, "center") ? CENTRE : !strcmp(v, "right") || !strcmp(v, "end") || !strcmp(v, "decimal") ? RIGHT : LEFT; i16 at = twips("w:pos", 0); if (!(s->has & S_TABS)) s->p.ntabs = 0; s->has |= S_TABS; if (at > 0 && at < 0x3FFF && s->p.ntabs < TABS) s->p.tab[s->p.ntabs++] = at | (u16)t << 14; }
        } else if (IS("w:outlineLvl")) { i32 n; if ((v = x_attr("w:val")) != NULL && (n = to_num(v)) >= 0 && n < 3 && !(s->has & S_HEAD)) { s->has |= S_HEAD; s->p.style = (u8)(HEAD1 + n); } }
        else if (IS("w:pStyle")) { v = x_attr("w:val"); if (v) { strncpy(s->base, v, 27); s->base[27] = 0; } }
        else if (IS("w:rPr")) { memset(&mark, 0, sizeof mark); look_in(&mark); s->mask = mark.mask; s->look = mark.look; }      /* of the paragraph's end */
        else if (IS("w:framePr") || IS("w:sectPr") || IS("w:pPrChange")) x_skip();
    }
}
static void add_(Style *to, const Style *s)     /* what s says goes over what to says */
{
    u8 i; to->look = (to->look & ~s->mask) | (s->look & s->mask); to->mask |= s->mask;
    if (s->has & S_LEFT) to->p.left = s->p.left; if (s->has & S_RIGHT) to->p.right = s->p.right; if (s->has & S_FIRST) to->p.first = s->p.first; if (s->has & S_BEFORE) to->p.before = s->p.before; if (s->has & S_AFTER) to->p.after = s->p.after; if (s->has & S_LINE) to->p.line = s->p.line;
    if (s->has & S_ALIGN) to->p.align = s->p.align; if (s->has & S_LIST) to->num = s->num; if (s->has & (S_LIST | S_LEFT)) to->p.level = s->p.level; if (s->has & S_FLAGS) to->p.flags |= s->p.flags; if (s->has & S_HEAD) to->p.style = s->p.style;
    if (s->has & S_TABS) { to->p.ntabs = s->p.ntabs; for (i = 0; i < TABS; i++) to->p.tab[i] = s->p.tab[i]; } to->has |= s->has;
}
static u16 style_no(const char *id) { u16 i; for (i = 0; i < nstyle; i++) if (!fmemcmp(styles[i].id, id, strlen(id) + 1)) return i; return NOBODY; }
static void with(Style *to, const char *id, u8 deep) { u16 i = *id ? style_no(id) : NOBODY; Style s; if (i == NOBODY || deep > 8) return; fmemcpy(&s, styles + i, sizeof s); with(to, s.base, deep + 1); add_(to, &s); }

static void read_theme(void)
{
    u8 k; char *to = NULL, *v; major[0] = minor[0] = 0; if (!zip_member("word/theme/theme1.xml") || !x_begin()) return;
    while ((k = x_next()) != X_END) if (k == X_OPEN) { if (IS("a:majorFont")) to = major; else if (IS("a:minorFont")) to = minor; else if (IS("a:latin") && to) { if ((v = x_attr("typeface")) != NULL) { strncpy(to, v, 31); to[31] = 0; } if (to == minor) return; to = NULL; } }
}
static void read_styles(void)
{
    u8 k, in = 0; char *v; static Style s; nstyle = 0; normal_ = NOBODY; if (!zip_member("word/styles.xml") || !x_begin()) return;
    while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:style") && in) { if (nstyle < STYLE_MAX) fmemcpy(styles + nstyle++, &s, sizeof s); in = 0; } continue; } if (k != X_OPEN) continue;
        if (IS("w:docDefaults")) { static Style d; memset(&d, 0, sizeof d); while ((k = x_next()) != X_END && !(k == X_CLOSE && IS("w:docDefaults"))) if (k == X_OPEN) { if (IS("w:rPr")) look_in(&d); else if (IS("w:pPr")) { Look m = d.mask, l = d.look; para_in(&d); d.mask = m; d.look = l; } } add_(&base_, &d); }
        else if (IS("w:style")) { memset(&s, 0, sizeof s); in = 1; if ((v = x_attr("w:styleId")) != NULL) { strncpy(s.id, v, 27); } v = x_attr("w:type"); if (v && !strcmp(v, "paragraph") && x_attr("w:default") && on()) normal_ = nstyle; if (v && (!strcmp(v, "table") || !strcmp(v, "numbering"))) { x_skip(); in = 0; } }
        else if (IS("w:name") && in) { v = x_attr("w:val"); if (v) { u8 a = lower[(u8)v[0]]; if (a == 'h' && !strncmp(v + 1, "eading ", 7) && v[8] >= '1' && v[8] <= '3' && !v[9]) { s.has |= S_HEAD; s.p.style = (u8)(HEAD1 + v[8] - '1'); } else if (a == 't' && !strcmp(v + 1, "itle")) { s.has |= S_HEAD; s.p.style = TITLE; } } }
        else if (IS("w:basedOn") && in) { if ((v = x_attr("w:val")) != NULL) strncpy(s.base, v, 27); }
        else if (IS("w:rPr") && in) look_in(&s); else if (IS("w:pPr") && in) { Look m = s.mask, l = s.look; para_in(&s); s.mask = m; s.look = l; }
    }
}
static void read_lists(void)
{
    u8 k, lev = 0; char *v; static List l; Num n; Style s; nlist = nnum = 0; if (!zip_member("word/numbering.xml") || !x_begin()) return; n.num = 0;
    while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:abstractNum") && nlist < LISTS) fmemcpy(list + nlist++, &l, sizeof l); continue; } if (k != X_OPEN) continue;
        if (IS("w:abstractNum")) { memset(&l, 0, sizeof l); if ((v = x_attr("w:abstractNumId")) != NULL) l.id = (u16)to_num(v); }
        else if (IS("w:lvl")) { v = x_attr("w:ilvl"); lev = v ? (u8)to_num(v) : 0; }
        else if (IS("w:numFmt")) { if (lev < 4 && (v = x_attr("w:val")) != NULL) l.kind[lev] = !strcmp(v, "bullet") ? BULLET : !strcmp(v, "none") ? NO_LIST : NUMBER; }
        else if (IS("w:pPr")) { memset(&s, 0, sizeof s); para_in(&s); if (lev < 4) { l.left[lev] = s.p.left; l.first[lev] = s.p.first; } }
        else if (IS("w:num")) { n.num = (v = x_attr("w:numId")) != NULL ? (u16)to_num(v) : 0; }
        else if (IS("w:abstractNumId")) { if ((v = x_attr("w:val")) != NULL && nnum < NUMS) { n.list = (u16)to_num(v); fmemcpy(num + nnum++, &n, sizeof n); } }
        else if (IS("w:lvlOverride")) x_skip();
    }
}
static void listed(Style *s)                    /* s->num: its list, if there is one */
{
    u16 i, j; List l; u8 v = s->p.level > 3 ? 3 : s->p.level; s->p.list = NO_LIST; s->p.level = v; if (!s->num) return; for (i = 0; i < nnum && num[i].num != s->num; i++) ; if (i == nnum) return;
    for (j = 0; j < nlist && list[j].id != num[i].list; j++) ; if (j == nlist) return; fmemcpy(&l, list + j, sizeof l); s->p.list = l.kind[v]; if (!(s->has & S_LEFT)) s->p.left = l.left[v]; if (!(s->has & S_FIRST)) s->p.first = l.first[v];
}

/* ---- the text ---- */
static Props par; static Look plook; static u8 in_cell, cell_n, cell_text; static u16 grid[TABS]; static u8 ngrid; static char head_id[24], foot_id[24];
static char *to_line;                           /* what goes above or below the page: into a line, not into the document */
static u8 fld;                                  /* in a header: 1 after a number of page was found, 2 while what it said last time comes */
static u8 ptext, brk, cut;                      /* the paragraph has text; a new page has to begin; the paragraph was cut there */
static void say(const u8 *s, u16 n, Look l) { if (to_line) { u16 k = (u16)strlen(to_line); if (fld == 2) return; while (n-- && k < 80) { if (*s == '&' && k < 79) to_line[k++] = '&'; to_line[k++] = (char)*s++; } to_line[k] = 0; } else { if (brk) { par.flags |= PAGE_BEFORE; brk = 0; } ptext = 1; b_text(s, n, l); } }
static void add_to(const char *s) { if (strlen(to_line) + strlen(s) < 81) strcat(to_line, s); }
static void one(u8 c, Look l) { say(&c, 1, l); }
static void run_in(const Look *before)          /* w:r is open */
{
    u8 k; Look l = *before; char *v; Style s; static char what[16]; while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:r")) return; continue; } if (k != X_OPEN) continue;
        if (IS("w:rPr")) { memset(&s, 0, sizeof s); look_in(&s); l = (l & ~s.mask) | (s.look & s.mask); }
        else if (IS("w:t")) { while ((k = x_next()) == X_TEXT) say(x_text, x_n, l); if (k == X_END) return; }
        else if (IS("w:tab") || IS("w:ptab")) { if (to_line) head_tab(to_line); else one(9, l); x_skip(); }
        else if (IS("w:br") || IS("w:cr")) { v = x_attr("w:type"); if (to_line) one(' ', l); else if (v && !strcmp(v, "page")) { if (in_cell) one(NEWLINE, l); else { if (ptext) { b_para(&par, l); par.flags = 0; ptext = 0; cut = 1; } brk = 1; } } else one(NEWLINE, l); x_skip(); }
        else if (IS("w:noBreakHyphen")) { one('-', l); x_skip(); } else if (IS("w:sym")) { v = x_attr("w:char"); if (v) { u32 c = 0; char *f; for (; *v; v++) c = c << 4 | (*v <= '9' ? *v - '0' : (*v | 32) - 'a' + 10); if ((f = x_attr("w:font")) != NULL) { Look m = l; FONT(m) = font_of(f); one((u8)c, m); } } x_skip(); }
        else if (IS("w:instrText")) { k = x_next(); if (k == X_TEXT) { u16 i = 0, n = 0; while (i < x_n && x_text[i] == 32) i++; while (i < x_n && x_text[i] > 32 && n < 15) what[n++] = x_text[i++]; what[n] = 0; if (to_line && !strcmp(what, "PAGE")) { add_to("&p"); fld = 1; } if (to_line && !strcmp(what, "NUMPAGES")) { add_to("&n"); fld = 1; } } }
        else if (IS("w:fldChar")) { v = x_attr("w:fldCharType"); if (v && !strcmp(v, "separate") && fld) fld = 2; if (v && !strcmp(v, "end")) fld = 0; x_skip(); }
        else if (IS("w:drawing") || IS("w:pict") || IS("w:object")) { lost |= L_PICTURE; x_skip(); } else if (IS("w:footnoteReference") || IS("w:endnoteReference") || IS("w:commentReference")) { lost |= L_OTHER; x_skip(); }
        else if (IS("mc:Fallback")) x_skip(); else if (IS("mc:AlternateContent") || IS("mc:Choice")) ; else x_skip();
    }
}
static void inside(const char *end)             /* a paragraph, or what holds runs in it */
{
    u8 k; char *v; while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (!strcmp(x_name, end)) return; continue; } if (k != X_OPEN) continue;
        if (IS("w:r")) run_in(&plook); else if (IS("w:hyperlink")) inside("w:hyperlink"); else if (IS("w:ins")) inside("w:ins"); else if (IS("w:smartTag")) inside("w:smartTag"); else if (IS("w:sdt") || IS("w:sdtContent")) ; else if (IS("w:sdtPr") || IS("w:del") || IS("w:moveFrom")) x_skip();
        else if (IS("w:fldSimple")) { v = x_attr("w:instr"); if (to_line && v && (strstr(v, "NUMPAGES") || strstr(v, "PAGE"))) { add_to(strstr(v, "NUMPAGES") ? "&n" : "&p"); x_skip(); } else inside("w:fldSimple"); }
        else if (IS("m:oMath") || IS("m:oMathPara")) { lost |= L_OTHER; x_skip(); }
    }
}
static void paragraph(void)                     /* w:p is open */
{
    u8 k; Style own; Look end_look; now_ = base_; if (!in_cell && !to_line) ptext = brk = cut = 0; memset(&own, 0, sizeof own); k = x_next();
    if (k == X_OPEN && IS("w:pPr")) { para_in(&own); k = x_next(); }
    if (own.base[0]) with(&now_, own.base, 0); else if (normal_ != NOBODY) { char id[28]; fmemcpy(id, styles[normal_].id, 28); with(&now_, id, 0); }
    plook = now_.look; { Style o = own; o.mask = 0; now_.has &= ~(S_LEFT | S_FIRST) | (own.has & S_LIST ? 0 : S_LEFT | S_FIRST); add_(&now_, &o); } end_look = (plook & ~own.mask) | (own.look & own.mask); listed(&now_);
    if (to_line) { if (to_line[0]) { x_skip(); return; } if (now_.p.align == CENTRE) add_to("&c"); else if (now_.p.align == RIGHT) add_to("&r"); }
    else if (!in_cell) { k = k | (par.flags & PAGE_BEFORE ? 128 : 0); par = now_.p; if (k & 128) par.flags |= PAGE_BEFORE; k &= 127; } else if (!cell_text) { cell_text = 1; if (!cell_n) { par = now_.p; par.left = par.right = par.first = 0; par.list = NO_LIST; par.ntabs = 0; } } else one(NEWLINE, plook);
    if (k == X_OPEN) { if (IS("w:r")) run_in(&plook); else if (IS("w:hyperlink")) inside("w:hyperlink"); else if (IS("w:ins")) inside("w:ins"); else if (IS("w:sdt") || IS("w:smartTag") || IS("mc:AlternateContent")) ; else x_skip(); }
    if (!(k == X_CLOSE && IS("w:p"))) inside("w:p");
    if (!in_cell && !to_line) { if (!brk || !cut) b_para(&par, end_look); par.flags = brk ? PAGE_BEFORE : 0; }
}
static void read_page(void)                     /* w:sectPr is open */
{
    u8 k; char *v; while ((k = x_next()) != X_END) {
        if (k == X_CLOSE) { if (IS("w:sectPr")) return; continue; } if (k != X_OPEN) continue;
        if (IS("w:pgSz")) { page.w = twips("w:w", 11906); page.h = twips("w:h", 16838); }
        else if (IS("w:pgMar")) { i16 t = twips("w:top", 1440), b = twips("w:bottom", 1440); page.left = twips("w:left", 1440); page.right = twips("w:right", 1440); page.top = t < 0 ? -t : t; page.bottom = b < 0 ? -b : b; }
        else if (IS("w:headerReference") || IS("w:footerReference")) { char *to = IS("w:headerReference") ? head_id : foot_id; v = x_attr("w:type"); if (!v || !strcmp(v, "default")) if ((v = x_attr("r:id")) != NULL) { strncpy(to, v, 23); to[23] = 0; } }
        else if (IS("w:cols")) { v = x_attr("w:num"); if (v && to_num(v) > 1) lost |= L_OTHER; }
    }
}
static void part(const char *id, char *line)    /* the text above or below */
{
    u8 k; char *v; static char name[60]; if (!*id || !zip_member("word/_rels/document.xml.rels") || !x_begin()) return; name[0] = 0;
    while ((k = x_next()) != X_END) if (k == X_OPEN && IS("Relationship") && (v = x_attr("Id")) != NULL && !strcmp(v, id) && (v = x_attr("Target")) != NULL) { if (v[0] == '/') strncpy(name, v + 1, 59); else { strcpy(name, "word/"); strncat(name, v, 54); } break; }
    if (!name[0] || !zip_member(name) || !x_begin()) return; to_line = line; in_cell = fld = 0; while ((k = x_next()) != X_END) if (k == X_OPEN && IS("w:p")) paragraph(); to_line = NULL;
}
void docx_read(Seq *to)
{
    u8 k, deep = 0; char *v; static char text_[] = "word/document.xml";
    if (!styles) styles = (Style FAR *)mem_big(STYLE_MAX * sizeof(Style)); if (!list) list = (List FAR *)mem_big(LISTS * sizeof(List)); if (!num) num = (Num FAR *)mem_big(NUMS * sizeof(Num)); if (!styles || !list || !num) fail(E_MEMORY);
    memset(&base_, 0, sizeof base_); base_.p = plain; base_.look = LOOK(font_of("Times New Roman"), 20, 0, 0); to_line = NULL; head_id[0] = foot_id[0] = 0; in_cell = 0;
    read_theme(); read_styles(); read_lists(); if (!zip_member(text_) || !x_begin()) fail(E_FORMAT);
    { Style n = base_; if (normal_ != NOBODY) { char id[28]; fmemcpy(id, styles[normal_].id, 28); with(&n, id, 0); } plain_look = n.look; } b_begin(to); par = plain; par.flags = 0;
    while ((k = x_next()) != X_END) {
        if (full) fail(E_MEMORY);
        if (k == X_CLOSE) {
            if (IS("w:tbl")) { if (!--deep) { in_cell = 0; } } else if (IS("w:tr") && deep == 1) { u8 i; u16 x = 0; par.ntabs = 0; par.align = LEFT; for (i = 0; i + 1 < ngrid; i++) { x += grid[i]; if (x && x < 0x3FFF) par.tab[par.ntabs++] = x; } b_para(&par, plook); par.flags = 0; }
            continue;
        }
        if (k != X_OPEN) continue;
        if (IS("w:p")) paragraph(); else if (IS("w:sectPr")) read_page();
        else if (IS("w:tbl")) { lost |= L_TABLE; if (!deep++) { ngrid = 0; in_cell = 1; } } else if (IS("w:gridCol") && deep == 1) { if (ngrid < TABS) grid[ngrid++] = twips("w:w", 1000); }
        else if (IS("w:tr") && deep == 1) { cell_n = 0; cell_text = 0; } else if (IS("w:tc")) { if (cell_text) { one(9, plook); cell_n++; cell_text = 0; } }
        else if (IS("w:tblPr") || IS("w:trPr") || IS("w:tcPr") || IS("w:sdtPr") || IS("w:del") || IS("mc:Fallback")) x_skip();
    }
    b_end(); if (full) fail(E_MEMORY); v = page.head; v[0] = 0; page.foot[0] = 0; part(head_id, page.head); part(foot_id, page.foot);
    if (page.w < 2880 || page.h < 2880 || page.left + page.right + 1440u > page.w || page.top + page.bottom + 1440u > page.h) { page.w = 11906; page.h = 16838; page.left = page.right = page.top = page.bottom = 1440; }
}

/* ---- writing ---- */
#define XML "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
#define NS " xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
static void val(const char *tag, i32 v) { puts_("<w:"); puts_(tag); puts_(" w:val=\""); putn(v); puts_("\"/>"); }
static void sval(const char *tag, const char *v) { puts_("<w:"); puts_(tag); puts_(" w:val=\""); puts_(v); puts_("\"/>"); }
static void hex6(u32 c) { static const char d[] = "0123456789ABCDEF"; u8 i, b; for (i = 0; i < 3; i++) { b = (u8)c; c >>= 8; putch_(d[b >> 4]); putch_(d[b & 15]); } }
static void flag_out(const char *tag, u8 is, u8 was) { if (is && !was) { puts_("<w:"); puts_(tag); puts_("/>"); } else if (was && !is) sval(tag, "0"); }
static void look_out(Look l, u8 whole)          /* only what is not as in the rest of the document, or all of it */
{
    Look o = plain_look; u8 f = FLAGS(l), g = whole ? 0 : FLAGS(o); if (!whole && l == o) return; puts_("<w:rPr>");
    if (whole || FONT(l) != FONT(o)) { char *s = fonts[FONT(l)]; u8 k; puts_("<w:rFonts w:ascii=\""); for (k = 0; k < 2; k++) { x_put((u8 *)s, (u16)strlen(s)); puts_(k ? "\"/>" : "\" w:hAnsi=\""); } }
    flag_out("b", f & BOLD, g & BOLD); flag_out("i", f & ITALIC, g & ITALIC); flag_out("strike", f & STRIKE, g & STRIKE); if (COLOUR(l) != (whole ? 0 : COLOUR(o))) { if (COLOUR(l)) { puts_("<w:color w:val=\""); hex6(colours[COLOUR(l)]); puts_("\"/>"); } else sval("color", "auto"); }
    if (whole || SIZE(l) != SIZE(o)) { val("sz", SIZE(l)); val("szCs", SIZE(l)); } if ((f ^ g) & UNDER) sval("u", f & UNDER ? "single" : "none"); if ((f ^ g) & (SUPER | SUB)) sval("vertAlign", f & SUPER ? "superscript" : f & SUB ? "subscript" : "baseline"); puts_("</w:rPr>");
}
static const char *const style_id[STYLES] = { "", "Heading1", "Heading2", "Heading3", "Title" };
static const char *const side[4] = { "left", "center", "right", "both" };
static void run_out(const u8 FAR *s, u16 n, Look l)
{
    u16 k; puts_("<w:r>"); look_out(l, 0);
    while (n) { for (k = 0; k < n && s[k] != 9 && s[k] != NEWLINE; k++) ; if (k) { puts_("<w:t xml:space=\"preserve\">"); x_put(s, k); puts_("</w:t>"); s += k; n -= k; } if (n && (*s == 9 || *s == NEWLINE)) { puts_(*s == 9 ? "<w:tab/>" : "<w:br/>"); s++; n--; } }
    puts_("</w:r>");
}
static void line_out(const char *s, u8 foot)    /* above or below the page: left, centre, right */
{
    static char b[82]; u8 n = 0, f = 0; Look l = plain_look; puts_(XML); puts_(foot ? "<w:ftr" : "<w:hdr"); puts_(NS "><w:p><w:pPr><w:tabs><w:tab w:val=\"center\" w:pos=\""); putn(TEXT_W() / 2); puts_("\"/><w:tab w:val=\"right\" w:pos=\""); putn(TEXT_W()); puts_("\"/></w:tabs></w:pPr>");
#define OUT_() { if (n) { run_out((u8 *)b, n, l); n = 0; } }
    for (; *s; s++) {
        if (*s != '&' || !s[1]) { b[n++] = *s; continue; } s++;
        switch (*s) {
        case 'l': break; case 'c': OUT_() if (!f) { run_out((u8 *)"\t", 1, l); f = 1; } break; case 'r': OUT_() while (f < 2) { run_out((u8 *)"\t", 1, l); f++; } break;
        case 'p': case 'n': OUT_() puts_("<w:fldSimple w:instr=\""); puts_(*s == 'p' ? "PAGE" : "NUMPAGES"); puts_("\">"); run_out((u8 *)"1", 1, l); puts_("</w:fldSimple>"); break;
        case '&': b[n++] = '&'; break; default: b[n++] = '&'; b[n++] = *s; }
    }
    OUT_() puts_(foot ? "</w:p></w:ftr>" : "</w:p></w:hdr>");
}
static u16 groups;                              /* of numbered paragraphs that follow each other */
static void para_out(u16 p, Rec FAR *r)
{
    static Props q; Run FAR *u; u16 k, i; u8 j; fmemcpy(&q, &r->p, sizeof q); puts_("<w:p><w:pPr>"); if (q.style && q.style < STYLES) sval("pStyle", style_id[q.style]); if (q.flags & KEEP_NEXT) puts_("<w:keepNext/>"); if (q.flags & PAGE_BEFORE) puts_("<w:pageBreakBefore/>");
    if (q.list == NUMBER && (!groups || (!q.level && number_of(p) == 1))) { groups++; r = rec(p); }
    if (q.list) { puts_("<w:numPr>"); val("ilvl", q.level); val("numId", q.list == BULLET ? 1 : 1 + groups); puts_("</w:numPr>"); }
    if (q.ntabs) { puts_("<w:tabs>"); for (j = 0; j < q.ntabs; j++) { puts_("<w:tab w:val=\""); puts_(side[q.tab[j] >> 14]); puts_("\" w:pos=\""); putn(q.tab[j] & 0x3FFF); puts_("\"/>"); } puts_("</w:tabs>"); }
    if (q.before || q.after || q.line != 240) { puts_("<w:spacing w:before=\""); putn(q.before); puts_("\" w:after=\""); putn(q.after); puts_("\" w:line=\""); putn(q.line); puts_("\" w:lineRule=\"auto\"/>"); } if (q.list || q.left || q.right || q.first) { puts_("<w:ind w:left=\""); putn(q.left); puts_("\" w:right=\""); putn(q.right); puts_(q.first < 0 ? "\" w:hanging=\"" : "\" w:firstLine=\""); putn(q.first < 0 ? -q.first : q.first); puts_("\"/>"); } if (q.align & 3) sval("jc", side[q.align & 3]);
    look_out(r->nr ? RUNS(r)[r->nr - 1].l : r->last, 0); puts_("</w:pPr>"); for (k = i = 0, u = RUNS(r); k < r->nr; k++, u++) { run_out(TEXT(r) + i, u->n, u->l); i += u->n; } puts_("</w:p>");
}
#define PART(name, type) "<Override PartName=\"/word/" name ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml." type "+xml\"/>"
#define REL "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
void docx_write(void)
{
    u16 p, k, i; u8 g; out_file(); zip_begin();
    zip_add("[Content_Types].xml"); puts_(XML "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>");
    puts_(PART("document", "document.main") PART("styles", "styles") PART("numbering", "numbering")); if (page.head[0]) puts_(PART("header1", "header")); if (page.foot[0]) puts_(PART("footer1", "footer")); puts_("</Types>");
    zip_add("_rels/.rels"); puts_(XML "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" REL "officeDocument\" Target=\"word/document.xml\"/></Relationships>");
    zip_add("word/_rels/document.xml.rels"); puts_(XML "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"" REL "styles\" Target=\"styles.xml\"/><Relationship Id=\"rId2\" Type=\"" REL "numbering\" Target=\"numbering.xml\"/>");
    if (page.head[0]) puts_("<Relationship Id=\"rId3\" Type=\"" REL "header\" Target=\"header1.xml\"/>"); if (page.foot[0]) puts_("<Relationship Id=\"rId4\" Type=\"" REL "footer\" Target=\"footer1.xml\"/>"); puts_("</Relationships>");
    zip_add("word/styles.xml"); puts_(XML "<w:styles" NS "><w:docDefaults><w:rPrDefault>"); look_out(plain_look, 1); puts_("</w:rPrDefault><w:pPrDefault><w:pPr><w:spacing w:before=\"0\" w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults><w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>");
    for (g = 1; g < STYLES; g++) { puts_("<w:style w:type=\"paragraph\" w:styleId=\""); puts_(style_id[g]); puts_("\"><w:name w:val=\""); if (g == TITLE) puts_("Title"); else { puts_("heading "); putn(g); } puts_("\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/>"); if (g != TITLE) { puts_("<w:pPr>"); val("outlineLvl", g - 1); puts_("</w:pPr>"); } puts_("</w:style>"); } puts_("</w:styles>");
    zip_add("word/document.xml"); puts_(XML "<w:document" NS "><w:body>"); groups = 0;
    for (p = 0; p < doc.count; p++) { if (!(p & 63) && working(p / 64, doc.count / 64 + 1)) fail(E_STOP); para_out(p, rec(p)); }
    puts_("<w:sectPr>"); if (page.head[0]) puts_("<w:headerReference w:type=\"default\" r:id=\"rId3\"/>"); if (page.foot[0]) puts_("<w:footerReference w:type=\"default\" r:id=\"rId4\"/>");
    puts_("<w:pgSz w:w=\""); putn(page.w); puts_("\" w:h=\""); putn(page.h); if (page.w > page.h) puts_("\" w:orient=\"landscape"); puts_("\"/><w:pgMar w:top=\""); putn(page.top); puts_("\" w:right=\""); putn(page.right); puts_("\" w:bottom=\""); putn(page.bottom); puts_("\" w:left=\""); putn(page.left); puts_("\" w:header=\"708\" w:footer=\"708\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>");
    zip_add("word/numbering.xml"); puts_(XML "<w:numbering" NS ">");
    for (g = 0; g < 2; g++) {
        puts_("<w:abstractNum w:abstractNumId=\""); putn(g); puts_("\"><w:multiLevelType w:val=\"hybridMultilevel\"/>");
        for (k = 0; k < 4; k++) { puts_("<w:lvl w:ilvl=\""); putn(k); puts_("\"><w:start w:val=\"1\"/>"); sval("numFmt", g ? "decimal" : "bullet"); if (g) { puts_("<w:lvlText w:val=\"%"); putn(k + 1); puts_(".\"/>"); } else puts_("<w:lvlText w:val=\"\xE2\x80\xA2\"/>"); puts_("<w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\""); putn(720 * (k + 1)); puts_("\" w:hanging=\"360\"/></w:pPr></w:lvl>"); } puts_("</w:abstractNum>");
    }
    puts_("<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>"); for (i = 1; i <= groups; i++) { puts_("<w:num w:numId=\""); putn(i + 1); puts_("\"><w:abstractNumId w:val=\"1\"/><w:lvlOverride w:ilvl=\"0\"><w:startOverride w:val=\"1\"/></w:lvlOverride></w:num>"); } puts_("</w:numbering>");
    if (page.head[0]) { zip_add("word/header1.xml"); line_out(page.head, 0); } if (page.foot[0]) { zip_add("word/footer1.xml"); line_out(page.foot, 1); }
    zip_end();
}
