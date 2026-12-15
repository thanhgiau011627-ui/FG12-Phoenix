#!/usr/bin/env bash
# Run the QEMU build. Normally invoked through `make run`.
set -euo pipefail

cd "$(dirname "$0")/../.."
BUILD_DIR="${BUILD_DIR:-build/qemu-virt}"

exec qemu-system-aarch64 \
    -machine virt \
    -cpu cortex-a53 \
    -m 512M \
    -nographic \
    -kernel "$BUILD_DIR/fg12.bin"
