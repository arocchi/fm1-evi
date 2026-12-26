/* SPDX-License-Identifier: MIT */
/* The little of stdio the host simulator names, for its WebAssembly build (no output: libc.c) */
#pragma once
#include <stddef.h>
#include <stdarg.h>
typedef struct wl_file FILE;
extern FILE *stdout, *stderr;
#define SEEK_SET 0
#define SEEK_END 2
int printf(const char *f, ...);
int fprintf(FILE *s, const char *f, ...);
int snprintf(char *b, size_t n, const char *f, ...);
int sscanf(const char *s, const char *f, ...);
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
size_t fread(void *p, size_t s, size_t n, FILE *f);
char *fgets(char *b, int n, FILE *f);
int fseek(FILE *f, long o, int w);
long ftell(FILE *f);
int fflush(FILE *f);
void perror(const char *s);
