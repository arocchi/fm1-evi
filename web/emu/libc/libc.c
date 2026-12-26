/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 Alessio Rocchi */
/* The C library the host simulator needs in WebAssembly, for a plain clang --target=wasm32 build with no
 * Emscripten or WASI SDK: mem* and str*, number parsing, a bump allocator, and quiet stdio (the page never
 * runs the simulator's scripts). The clock is WASI's clock_time_get, which the page's worklet provides. */
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include "include/stdio.h"
#include "include/stdlib.h"
#include "include/string.h"
#include "include/time.h"

FILE *stdout, *stderr;

void *memcpy(void *d, const void *s, size_t n)
{
    uint8_t *a = d;
    const uint8_t *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *a = d;
    const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else while (n--) a[n] = b[n];
    return d;
}
void *memset(void *d, int c, size_t n)
{
    uint8_t *a = d;
    while (n--) *a++ = (uint8_t)c;
    return d;
}
int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for (; n; n--, x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return (uint8_t)*a - (uint8_t)*b;
}
int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        if (*a != *b) return (uint8_t)*a - (uint8_t)*b;
        if (!*a) return 0;
    }
    return 0;
}
char *strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (!*s) return 0;
    }
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++) != 0) {} return r; }
char *strncpy(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}

long strtol(const char *s, char **end, int base)
{
    long v = 0;
    int neg = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2, base = 16;
    if (base == 0) base = 10;
    for (;; s++) {
        int d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'z' ? *s - 'a' + 10
              : *s >= 'A' && *s <= 'Z' ? *s - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * base + d;
    }
    if (end) *end = (char *)s;
    return neg ? -v : v;
}
int atoi(const char *s) { return (int)strtol(s, 0, 10); }
double atof(const char *s)
{
    double v = 0, f = 0.1;
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    for (; *s >= '0' && *s <= '9'; s++) v = v * 10 + (*s - '0');
    if (*s == '.')
        for (s++; *s >= '0' && *s <= '9'; s++, f *= 0.1) v += (*s - '0') * f;
    return neg ? -v : v;
}
int abs(int x) { return x < 0 ? -x : x; }

/* a bump allocator: the simulator allocates a little at boot and never frees */
extern unsigned char __heap_base;
static uintptr_t brk_at;
void *malloc(size_t n)
{
    void *p;
    if (!brk_at) brk_at = (uintptr_t)&__heap_base;
    brk_at = (brk_at + 15u) & ~(uintptr_t)15u;
    p = (void *)brk_at;
    brk_at += n;
    if (brk_at > __builtin_wasm_memory_size(0) * 65536u &&
        __builtin_wasm_memory_grow(0, (brk_at >> 16) + 1 - __builtin_wasm_memory_size(0)) == (size_t)-1)
        return 0;
    return p;
}
void *calloc(size_t n, size_t s) { void *p = malloc(n * s); if (p) memset(p, 0, n * s); return p; }
void *realloc(void *p, size_t n) { void *q = malloc(n); if (p && q) memcpy(q, p, n); return q; }
void free(void *p) { (void)p; }
void exit(int c) { (void)c; __builtin_trap(); }
void abort(void) { __builtin_trap(); }

/* stdio: nothing to write to */
int printf(const char *f, ...) { (void)f; return 0; }
int fprintf(FILE *s, const char *f, ...) { (void)s, (void)f; return 0; }
int snprintf(char *b, size_t n, const char *f, ...) { if (n) b[0] = 0; (void)f; return 0; }
int sscanf(const char *s, const char *f, ...) { (void)s, (void)f; return 0; }
FILE *fopen(const char *p, const char *m) { (void)p, (void)m; return 0; }
int fclose(FILE *f) { (void)f; return 0; }
size_t fwrite(const void *p, size_t s, size_t n, FILE *f) { (void)p, (void)s, (void)f; return n; }
size_t fread(void *p, size_t s, size_t n, FILE *f) { (void)p, (void)s, (void)n, (void)f; return 0; }
char *fgets(char *b, int n, FILE *f) { (void)b, (void)n, (void)f; return 0; }
int fseek(FILE *f, long o, int w) { (void)f, (void)o, (void)w; return -1; }
long ftell(FILE *f) { (void)f; return -1; }
int fflush(FILE *f) { (void)f; return 0; }
void perror(const char *s) { (void)s; }

double log10(double x)               /* (the simulator's dB readout only) */
{
    int e = 0;
    double y, t, t2;
    if (x <= 0) return -300;
    while (x >= 2) x *= 0.5, e++;
    while (x < 1) x *= 2, e--;
    t = (x - 1) / (x + 1), t2 = t * t;
    y = 2 * t * (1 + t2 * (1.0 / 3 + t2 * (1.0 / 5 + t2 * (1.0 / 7 + t2 / 9))));
    return (y + e * 0.69314718055994531) * 0.43429448190325182;
}

__attribute__((import_module("wasi_snapshot_preview1"), import_name("clock_time_get")))
int wasi_clock_time_get(int id, unsigned long long precision, unsigned long long *out);
int clock_gettime(int id, struct timespec *t)
{
    unsigned long long ns = 0;
    wasi_clock_time_get(id, 1000, &ns);
    t->tv_sec = (time_t)(ns / 1000000000ull);
    t->tv_nsec = (long)(ns % 1000000000ull);
    return 0;
}
