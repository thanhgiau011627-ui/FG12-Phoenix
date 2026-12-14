#ifndef FG12_FB_H
#define FG12_FB_H

#include "types.h"

/* 32-bit pixels. Colours below are invariant under an R<->B channel swap,
 * so they stay readable whichever pixel order the display pipe uses. */
#define FB_BLACK    0x00000000U
#define FB_WHITE    0x00FFFFFFU
#define FB_GREEN    0x0000FF00U
#define FB_MAGENTA  0x00FF00FFU

void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb_clear(uint32_t color);

#endif /* FG12_FB_H */
