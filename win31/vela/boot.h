/* boot.h - Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
int is_vela(char *file); int shell_on(void); BOOL shell_set(int on); BOOL shell_is(int on, char *vela);
int has_look(void); int look_on(void); BOOL look_set(int on);
void documents_dir(char *to); BOOL make_folder(char *s);
