#ifndef FG12_EXCEPTION_H
#define FG12_EXCEPTION_H

#include "types.h"

struct exception_frame {
    uint64_t regs[31]; /* x0 - x30 */
    uint64_t sp;
    uint64_t elr;
    uint64_t spsr;
    uint64_t esr;
    uint64_t far;
};

void exception_init(void);
void exception_handler(struct exception_frame *frame, uint64_t type);

#endif /* FG12_EXCEPTION_H */
