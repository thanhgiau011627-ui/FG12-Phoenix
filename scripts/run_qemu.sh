#!/usr/bin/env bash
set -euo pipefail

exec qemu-system-aarch64 \
    -machine virt \
    -cpu cortex-a53 \
    -m 512M \
    -nographic \
    -kernel build/fg12.bin
