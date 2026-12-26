/* SPDX-License-Identifier: MIT */
#pragma once
#include <stddef.h>
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
int atoi(const char *s);
double atof(const char *s);
long strtol(const char *s, char **end, int base);
void exit(int c) __attribute__((noreturn));
void abort(void) __attribute__((noreturn));
int abs(int x);
