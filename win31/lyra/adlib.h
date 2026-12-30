/* adlib.h - Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
extern u8 ad_reg[256], ad_hits[9];
extern volatile u8 ad_on, ad_end;
extern volatile u32 ad_now;
int  ad_open(void); void ad_close(void);
void ad_seek(u32 ms); void ad_play(void); void ad_pause(void);
void ad_volume(u8 steps);
