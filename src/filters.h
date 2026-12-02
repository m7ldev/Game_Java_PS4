/* Game Java - picture filters (filters.c) */
#ifndef M7L_FILTERS_H
#define M7L_FILTERS_H
#include <stdint.h>
enum { FLT_OFF, FLT_SCALE2X, FLT_SCALE3X, FLT_SCALE4X, FLT_EAGLE, FLT_2XSAI, FLT_SUPER2XSAI, FLT_SUPEREAGLE,
       FLT_XBR, FLT_CRT, FLT_LCD, FLT_COUNT };
const char *flt_name(int id);
int flt_factor(int id);
/* dst holds (w * f) x (h * f) pixels; Scale4x needs room for 16 + 4 times the source */
void flt_apply(int id, const uint32_t *src, int w, int h, int stride, uint32_t *dst);
/* xBR 2x of a w x h picture (stride w) */
void flt_xbr(const uint32_t *src, int w, int h, uint32_t *dst);
/* the same in two steps (rows y0..y1 of the source can go to different threads);
   Scale4x = two Scale2x passes (the caller runs them) */
int flt_prepare(int id, const uint32_t *src, int w, int h, int stride);
void flt_rows(int id, uint32_t *dst, int y0, int y1);
/* rotation r * 90 degrees clockwise; the result is h x w for r = 1 or 3 */
void flt_rotate(const uint32_t *src, int w, int h, int stride, int r, uint32_t *dst);
#endif
