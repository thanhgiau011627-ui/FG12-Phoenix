#ifndef FG12_TIMER_H
#define FG12_TIMER_H

#include "types.h"

uint64_t timer_get_freq(void);
uint64_t timer_get_cnt(void);
void timer_delay_us(uint64_t us);
void timer_delay_ms(uint32_t ms);

#endif /* FG12_TIMER_H */
