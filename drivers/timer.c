#include "timer.h"

uint64_t timer_get_freq(void)
{
    uint64_t freq;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq));
    return freq;
}

uint64_t timer_get_cnt(void)
{
    uint64_t cnt;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(cnt));
    return cnt;
}

void timer_delay_us(uint64_t us)
{
    uint64_t freq = timer_get_freq();
    /* Avoid 64-bit overflow by doing ticks = (us * freq) / 1000000 */
    uint64_t ticks = (us * freq) / 1000000ULL;
    uint64_t start = timer_get_cnt();

    while ((timer_get_cnt() - start) < ticks) {
        __asm__ volatile("nop");
    }
}

void timer_delay_ms(uint32_t ms)
{
    uint64_t freq = timer_get_freq();
    uint64_t ticks = ((uint64_t)ms * freq) / 1000ULL;
    uint64_t start = timer_get_cnt();

    while ((timer_get_cnt() - start) < ticks) {
        __asm__ volatile("nop");
    }
}
