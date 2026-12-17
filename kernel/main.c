#include "types.h"
#include "kernel/console.h"
#include "kernel/dtb.h"
#include "kernel/fdt.h"
#include "kernel/memmap.h"
#include "hal/arch.h"
#include "hal/board.h"

static struct memmap g_memmap;   /* in .bss: keeps the boot stack small */

void kernel_main(uint64_t dtb_addr)
{
    arch_early_init();
    (void)board_init();

    struct boot_report report = {
        .dtb_addr        = dtb_addr,
        .dtb_ok          = dtb_is_valid(dtb_addr),
        .privilege_level = arch_privilege_level(),
    };

    kputs("[FG#12] Phoenix bare-metal kernel booted!\n");
    kputs("arch:       "); kputs(arch_name());  kputc('\n');
    kputs("board:      "); kputs(board_name()); kputc('\n');
    kputs("priv level: "); kput_hex(report.privilege_level); kputc('\n');
    kputs("timer freq: "); kput_hex(arch_timer_freq());      kputc('\n');
    kputs("dtb_addr:   "); kput_hex(report.dtb_addr);        kputc('\n');
    kputs("dtb magic:  "); kputs(report.dtb_ok ? "OK\n" : "MISSING/BAD\n");

    if (report.dtb_ok) {
        int rc = fdt_get_memmap((const void *)(uintptr_t)dtb_addr, &g_memmap);

        if (rc == FDT_OK) {
            memmap_dump(&g_memmap);
        } else {
            kputs("fdt:        "); kputs(fdt_strerror(rc)); kputc('\n');
        }
    }

    arch_delay_ms(10U);
    kputs("timer 10ms: OK\n");

    board_signal_boot(&report);   /* boards without extra channels return */

    arch_halt();
}
