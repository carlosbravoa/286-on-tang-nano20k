/* hot.h - what is written in assembly.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
u16 __far __cdecl h_word(const u8 FAR *s, u16 n, const u16 FAR *wid, u16 *wide);
void caret_begin(void); void caret_end(void);
