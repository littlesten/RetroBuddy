/*
 * RetroBuddy: number reading as it was before glibc 2.38, under the names
 * newer headers give it, so the core also loads on older systems.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#if defined(__linux__)
#include <stdarg.h>
long strtol_old(const char *, char **, int) __asm__("strtol");
unsigned long strtoul_old(const char *, char **, int) __asm__("strtoul");
long long strtoll_old(const char *, char **, int) __asm__("strtoll");
unsigned long long strtoull_old(const char *, char **, int) __asm__("strtoull");
int vsscanf_old(const char *, const char *, va_list) __asm__("vsscanf");
long __isoc23_strtol(const char *s, char **e, int b) { return strtol_old(s, e, b); }
unsigned long __isoc23_strtoul(const char *s, char **e, int b) { return strtoul_old(s, e, b); }
long long __isoc23_strtoll(const char *s, char **e, int b) { return strtoll_old(s, e, b); }
unsigned long long __isoc23_strtoull(const char *s, char **e, int b) { return strtoull_old(s, e, b); }
int __isoc23_sscanf(const char *s, const char *f, ...) { va_list a; va_start(a, f); int r = vsscanf_old(s, f, a); va_end(a); return r; }
#endif
