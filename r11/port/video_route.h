/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef R9_ROUTE_H
#define R9_ROUTE_H
#include "cp_screen.h"
struct route;
struct route *route_create(const struct cp_screen_decoder *,struct cp_screen_decoder *,void *,int (*)(void *));
void route_size(struct route *,unsigned,unsigned);
int route_silent(struct route *);
int route_running(struct route *);
int route_poll(struct route *);
void route_free(struct route *);
#endif
