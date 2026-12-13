/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R9_MOVIE_H
#define R9_MOVIE_H
#include <stdint.h>
#include <stddef.h>
#define HEADER 4096u
#define SLOT 65536u
#define COUNT 32000u
#define MOVIE_LENGTH (HEADER + SLOT * COUNT)
int movie_init(unsigned char *,const unsigned char *,size_t);
int movie_slot(unsigned char *,const unsigned char *,size_t);
int movie_idr(const unsigned char *,size_t);
#endif
