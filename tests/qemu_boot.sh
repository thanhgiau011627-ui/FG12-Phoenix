#!/usr/bin/env bash
# Boot the QEMU build with several RAM sizes and check that the kernel reports
# the memory map it read from the DTB QEMU generated. Run via `make test-qemu`.
set -euo pipefail

cd "$(dirname "$0")/.."
command -v qemu-system-aarch64 >/dev/null || { echo "needs qemu-system-aarch64"; exit 1; }

make -s BOARD=qemu-virt

fail=0
# "<-m argument>:<expected total, as printed>"
for case in "256M:0x0000000010000000" "512M:0x0000000020000000" "1G:0x0000000040000000"; do
    ram="${case%%:*}"
    total="${case##*:}"
    out="$(timeout 4 qemu-system-aarch64 -machine virt -cpu cortex-a53 -m "$ram" \
            -nographic -kernel build/qemu-virt/fg12.bin 2>&1 || true)"

    for want in "dtb magic:  OK" \
                "ram[00]: 0x0000000040000000 + $total" \
                "ram total: $total" \
                "timer 10ms: OK"; do
        if ! grep -qF -- "$want" <<<"$out"; then
            echo "FAIL (-m $ram): missing line: $want"
            echo "$out" | sed 's/^/    /'
            fail=1
        fi
    done
    [ "$fail" -eq 0 ] && echo "ok  -m $ram"
done

exit "$fail"
