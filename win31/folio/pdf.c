/* pdf.c - the pages as a PDF.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Arial, Times New Roman and Courier New are the fonts that every reader has; any other TrueType font goes into the file. */
#include "text.h"
#include "lay.h"
#include "file.h"
#define PFONTS 60
static u32 FAR *at_; static u16 nobj; static struct { u8 f, s; } used_f[PFONTS]; static u8 nused;
static u8 cur; static u16 cur_size; static i32 cur_wide; static u8 cur_col;
static void obj(u16 n) { at_[n] = out_at(); putn(n); puts_(" 0 obj\n"); }
static u8 font_no(Look l) { u8 i, f = FONT(l), s = FLAGS(l) & 3; for (i = 0; i < nused; i++) if (used_f[i].f == f && used_f[i].s == s) return i; if (nused == PFONTS) return 0; used_f[nused].f = f; used_f[nused].s = s; return nused++; }
static void two(i32 a, i32 b) { putn(a); putch_(' '); putn(b); putch_(' '); }
static void pstr(const u8 FAR *s, u16 n) { static const char d[] = "01234567"; putch_('('); for (; n; n--, s++) { u8 c = *s; if (c == '(' || c == ')' || c == '\\') putch_('\\'); if (c < 32 || c > 126) { putch_('\\'); putch_(d[c >> 6]); putch_(d[c >> 3 & 7]); putch_(d[c & 7]); } else putch_(c); } putch_(')'); }
static void colour_to(u8 c)
{
    u32 v; u8 i, b; if (c == cur_col) return; cur_col = c; v = c ? colours[c] : 0; for (i = 0; i < 3; i++) { b = (u8)v; v >>= 8; if (b == 255) puts_("1 "); else { u16 q = (u16)(UMUL(b, 1000) / 255); puts_("0."); putch_('0' + q / 100); putch_('0' + q / 10 % 10); putch_('0' + q % 10); putch_(' '); } } puts_("rg\n");
}
static void bar(i16 x, i16 to, i16 y, u16 thick) { two(x, (i32)page.h - y - thick); two(to - x, thick); puts_("re f\n"); }
static void out(const u8 FAR *s, u16 n, Look l, const i16 *x, i16 y)      /* no tabs in it, so its spaces are all as much wider as the font's */
{
    u8 f = font_no(l), z = small_size(l), c = 0; u16 i, sz = z * 10, full_ = SIZE(l) * 10, gaps = 0, at_gap = 0, last = 0; i16 base = page.h - y + RAISE(l); i32 w = 0; u32 v = 0, v_gap = 0; const u16 FAR *wid = face_of(l)->wid;
    for (i = 0; i < n; i++) { if (c == 32 && s[i] != 32) { last = i; at_gap = gaps; v_gap = v; } c = s[i]; if (c == 32) gaps++; v += UMUL(wid[c], z); }
    if (at_gap) { i32 d = (i32)(x[last] - x[0]) * 10 - (i32)((v_gap * 25 + 256) >> 9); w = (d + (d < 0 ? -(i32)(at_gap / 2) : (i32)(at_gap / 2))) / (i32)at_gap; if (d < 15 && d > -15) w = 0; }
    colour_to(COLOUR(l)); puts_("BT "); if (f != cur || sz != cur_size) { puts_("/F"); putn(f); putch_(' '); putn(sz); puts_(" Tf "); cur = f; cur_size = sz; } if (w != cur_wide) { cur_wide = w; if (w < 0) { putch_('-'); w = -w; } putn(w / 10); putch_('.'); putch_((u8)('0' + (u8)(w % 10))); puts_(" Tw "); } two(x[0], base); puts_("Td ");
    pstr(s, n); puts_(" Tj ET\n"); if (FLAGS(l) & UNDER) bar(x[0], x[n], y + full_ / 10, MAX(8, full_ / 18)); if (FLAGS(l) & STRIKE) bar(x[0], x[n], y - full_ / 4, MAX(8, full_ / 18));
}
static const char *standard(const char *n, u8 s)
{
    static const char *const t[3][4] = { { "Helvetica", "Helvetica-Bold", "Helvetica-Oblique", "Helvetica-BoldOblique" }, { "Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic" }, { "Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique" } };
    if (!strcmp(n, "Arial") || !strcmp(n, "Helvetica") || !strcmp(n, "Liberation Sans") || !strcmp(n, "Helv") || !strcmp(n, "MS Sans Serif")) return t[0][s]; if (!strcmp(n, "Times New Roman") || !strcmp(n, "Times") || !strcmp(n, "Liberation Serif") || !strcmp(n, "Tms Rmn") || !strcmp(n, "MS Serif")) return t[1][s]; if (!strcmp(n, "Courier New") || !strcmp(n, "Liberation Mono") || !strcmp(n, "Courier")) return t[2][s]; return NULL;
}
static void name_out(const char *s, u8 st) { for (; *s; s++) if ((u8)*s > 32 && (u8)*s < 127 && !strchr("()<>[]{}/%#", *s)) putch_(*s); if (st) puts_(st == 1 ? ",Bold" : st == 2 ? ",Italic" : ",BoldItalic"); }
static void one_font(u8 i, u16 n)               /* three objects: the font, what it is like, its file */
{
    static u8 b[512], b2[54]; u8 f = used_f[i].f, s = used_f[i].s, sym, j; u16 file = n + 2; const char *t = standard(fonts[f], s); u32 len, k; u16 c, m; Face *z; u32 lp; Look l = LOOK(f, 24, s, 0);
    len = font_table(f, s, "head", 0, b, 54); if (len == 54 && !t) { if (font_table(f, s, "OS/2", 8, b, 2) == 2 && (b[1] & 2)) len = 0; } if (!t && len != 54) t = !strcmp(fonts[f], "Symbol") ? "Symbol" : !strcmp(fonts[f], "Wingdings") ? "ZapfDingbats" : standard("Arial", s);
    sym = !strcmp(fonts[f], "Symbol") || !strcmp(fonts[f], "Wingdings"); if (!sym && !t && font_table(f, s, "cmap", 4, b, 4) == 4 && b[1] == 3 && !b[3]) sym = 1;
    if (!t) for (j = 0; j < i; j++) if (used_f[j].f == f && font_table(f, used_f[j].s, "head", 0, b2, 54) == 54 && font_table(f, s, "head", 0, b, 54) == 54 && !memcmp(b, b2, 54)) { file = n + 2 - (i - j) * 3; break; }     /* Windows makes the bold of Symbol from the plain one: the same file, once */
    z = face_of(l); obj(n); puts_(t ? "<</Type/Font/Subtype/Type1/BaseFont/" : "<</Type/Font/Subtype/TrueType/BaseFont/"); if (t) puts_(t); else name_out(fonts[f], s); if (!sym) puts_("/Encoding/WinAnsiEncoding");
    puts_("/FirstChar 32/LastChar 255/FontDescriptor "); putn(n + 1); puts_(" 0 R/Widths["); for (c = 32; c < 256; c++) { putn((i32)((UMUL(z->wid[c], 1000) + 1024) >> 11)); putch_(' '); } puts_("]>>endobj\n");
    obj(n + 1); puts_("<</Type/FontDescriptor/FontName/"); if (t) puts_(t); else name_out(fonts[f], s); puts_(sym ? "/Flags 4" : "/Flags 32"); if (t) puts_("/FontBBox[-250 -300 1200 1000"); else { font_table(f, s, "head", 18, b, 26); m = (u16)b[0] << 8 | b[1]; puts_("/FontBBox["); for (c = 0; c < 4; c++) { putn((i32)(i16)((u16)b[18 + c * 2] << 8 | b[19 + c * 2]) * 1000 / m); putch_(' '); } }
    puts_("]/ItalicAngle "); putn(s & 2 ? -12 : 0); puts_("/Ascent "); putn((i32)((UMUL(z->asc, 1000)) >> 11)); puts_("/Descent "); putn(-(i32)((UMUL(z->desc, 1000)) >> 11)); puts_("/CapHeight 700/StemV "); putn(s & 1 ? 140 : 80); if (!t) { puts_("/FontFile2 "); putn(file); puts_(" 0 R"); } puts_(">>endobj\n");
    if (t) { obj(n + 2); puts_("null endobj\n"); return; }     /* every reader has the font, but not all with the same widths */
    if (file != n + 2) { obj(n + 2); puts_("null endobj\n"); return; }
    obj(n + 2); for (k = 0; (m = (u16)font_table(f, s, NULL, k, b, 512)) != 0 && m <= 512; k += m) ; puts_("<</Filter/FlateDecode/Length1 "); putn(k); puts_("/Length "); lp = out_at(); puts_("0000000000>>stream\n"); out_flush(); { u32 from = out_at(); pack_begin(1); for (k = 0; (m = (u16)font_table(f, s, NULL, k, b, 512)) != 0 && m <= 512; k += m) put(b, m); pack_end(); out_patch(lp, out_at() - from); } puts_("\nendstream endobj\n");
}
void pdf_write(void)
{
    u16 i, n; u32 lp, from, x; char s[44]; while (page_some(20)) if (working(MIN(npages, 90), 200)) fail(E_STOP);
    out_file(); n = npages; if (!at_ && !(at_ = (u32 FAR *)mem_big((MAXPAGES * 2 + PFONTS * 3 + 8) * 4u))) fail(E_MEMORY); nused = 0; nobj = 4 + n * 2; puts_("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
    for (i = 0; i < n; i++) {
        if (working(n + i, n * 2)) fail(E_STOP);
        obj(4 + i * 2); puts_("<</Type/Page/Parent 2 0 R/MediaBox[0 0 "); two(page.w / 20, page.h / 20); puts_("]/Resources 3 0 R/Contents "); putn(5 + i * 2); puts_(" 0 R>>endobj\n");
        obj(5 + i * 2); puts_("<</Filter/FlateDecode/Length "); lp = out_at(); puts_("0000000000>>stream\n"); out_flush(); from = out_at(); pack_begin(1); cur = 255; cur_col = 0; cur_size = 0; cur_wide = 0; puts_(".05 0 0 .05 0 0 cm\n"); page_out(i, out); pack_end(); out_patch(lp, out_at() - from); puts_("\nendstream endobj\n");
    }
    for (i = 0; i < nused; i++) one_font((u8)i, nobj + i * 3);
    obj(3); puts_("<</Font<<"); for (i = 0; i < nused; i++) { puts_("/F"); putn(i); putch_(' '); putn(nobj + i * 3); puts_(" 0 R"); } puts_(">>/ProcSet[/PDF/Text]>>endobj\n"); nobj += nused * 3;
    obj(2); puts_("<</Type/Pages/Count "); putn(n); puts_("/Kids["); for (i = 0; i < n; i++) { putn(4 + i * 2); puts_(" 0 R "); } puts_("]>>endobj\n"); obj(1); puts_("<</Type/Catalog/Pages 2 0 R>>endobj\n"); s[0] = 0; stamp('f', s); obj(nobj); puts_("<</Producer(Folio)/Title"); pstr((u8 FAR *)s, (u16)strlen(s)); puts_(">>endobj\n");
    x = out_at(); puts_("xref\n0 "); putn(nobj + 1); puts_("\n0000000000 65535 f \n"); for (i = 1; i <= nobj; i++) { u32 v = at_[i]; u8 k; for (k = 10; k--; v /= 10) s[k] = '0' + (char)(v % 10); put(s, 10); puts_(" 00000 n \n"); }
    puts_("trailer<</Size "); putn(nobj + 1); puts_("/Root 1 0 R/Info "); putn(nobj); puts_(" 0 R>>\nstartxref\n"); putn(x); puts_("\n%%EOF\n"); out_flush();
}
