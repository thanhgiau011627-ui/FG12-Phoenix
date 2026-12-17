#!/usr/bin/env bash
# Boot the QEMU build with several RAM sizes and check that the kernel reports
# the memory map it read from the DTB QEMU generated. Run via `make test-qemu`.
#
# Each boot is given up to 20 s to print its last line instead of a fixed
# timeout, so a slow QEMU start (WSL, CI) does not cause false failures.
set -euo pipefail

cd "$(dirname "$0")/.."

if ! command -v qemu-system-aarch64 >/dev/null; then
    echo "make test-qemu needs qemu-system-aarch64 (apt install qemu-system-arm)" >&2
    exit 1
fi

make -s BOARD=qemu-virt

# boot_log <-m value>: run QEMU until the kernel finishes booting, print its output.
boot_log() {
    local log pid
    log="$(mktemp)"
    qemu-system-aarch64 -machine virt -cpu cortex-a53 -m "$1" -nographic \
        -kernel build/qemu-virt/fg12.bin </dev/null >"$log" 2>&1 &
    pid=$!
    for _ in $(seq 1 100); do
        grep -qF "timer 10ms: OK" "$log" && break
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.2
    done
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    cat "$log"
    rm -f "$log"
}

fail=0
# "<-m argument>:<expected total, as printed>"
for case in "256M:0x0000000010000000" "512M:0x0000000020000000" "1G:0x0000000040000000"; do
    ram="${case%%:*}"
    total="${case##*:}"
    out="$(boot_log "$ram")"
    ok=1

    for want in "dtb magic:  OK" \
                "ram[00]: 0x0000000040000000 + $total" \
                "ram total: $total" \
                "timer 10ms: OK"; do
        if ! grep -qF -- "$want" <<<"$out"; then
            echo "FAIL (-m $ram): missing line: $want"
            ok=0
        fi
    done

    if [ "$ok" -eq 1 ]; then
        echo "ok  -m $ram"
    else
        echo "--- QEMU output ($(qemu-system-aarch64 --version | head -1)) ---"
        echo "$out" | sed 's/^/    /'
        fail=1
    fi
done

exit "$fail"
