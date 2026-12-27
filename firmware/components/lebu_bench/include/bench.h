/* What can the chip draw? Throwaway cases that use the same raster code as the app. */
#pragma once
#include "raster.h"
#include <stddef.h>
void bench_start(const char *name);          /* present | jpeg | blocks | blocks1 | hair | hair1 ; anything else stops */
bool bench_active(void);
void bench_draw(surf_t *s, uint32_t frame);  /* draws and times one frame */
void bench_presented(int64_t now_us);        /* call after each accepted frame */
int  bench_json(char *out, size_t n);
