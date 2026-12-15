#include "kernel/panic.h"
#include "kernel/console.h"
#include "hal/arch.h"
#include "hal/board.h"

static void print_field(const char *label, uint64_t value)
{
    kputs(label);
    kput_hex(value);
    kputc('\n');
}

_Noreturn void kernel_panic(const struct fault_info *info)
{
    kputs("\n!!! EXCEPTION CAUGHT: ");
    kputs(info->kind);
    kputs(" !!!\n");
    print_field("  pc        : ", info->pc);
    print_field("  syndrome  : ", info->syndrome);
    print_field("  fault addr: ", info->fault_addr);
    print_field("  cpu state : ", info->cpu_state);
    print_field("  sp        : ", info->sp);

    board_fault();   /* may reboot instead of returning */
    arch_halt();
}
