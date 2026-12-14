#include "fb.h"
#include "platform.h"

#ifdef PLATFORM_PHOENIX

/* Writes go straight to the splash buffer ABL left active. MMU is still off,
 * so these are Device-memory accesses: keep them aligned 32-bit stores. */
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    if (x >= PLAT_FB_WIDTH || y >= PLAT_FB_HEIGHT) {
        return;
    }
    if (x + w > PLAT_FB_WIDTH) {
        w = PLAT_FB_WIDTH - x;
    }
    if (y + h > PLAT_FB_HEIGHT) {
        h = PLAT_FB_HEIGHT - y;
    }

    for (uint32_t row = 0; row < h; row++) {
        volatile uint32_t *p = (volatile uint32_t *)
            (PLAT_FB_BASE + (uintptr_t)(y + row) * PLAT_FB_STRIDE + (uintptr_t)x * 4U);
        for (uint32_t col = 0; col < w; col++) {
            p[col] = color;
        }
    }
}

void fb_clear(uint32_t color)
{
    fb_fill_rect(0, 0, PLAT_FB_WIDTH, PLAT_FB_HEIGHT, color);
}

#else /* no framebuffer on the QEMU target */

void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    (void)x; (void)y; (void)w; (void)h; (void)color;
}

void fb_clear(uint32_t color)
{
    (void)color;
}

#endif
