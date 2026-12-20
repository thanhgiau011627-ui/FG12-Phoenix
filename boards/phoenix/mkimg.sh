#!/usr/bin/env bash
# Pack build/phoenix/fg12.bin into an Android boot image (header v2) that can be
# RAM-booted with `fastboot boot build/phoenix/fg12_boot.img`. Never flashes anything.
# Normally invoked through `make BOARD=phoenix img`.
#
# Needs AOSP mkbootimg (python script) and the stock DTB blob stock/dtb, which
# scripts/extract_stock.sh --boot-img stock/boot.img writes (no unpack_bootimg needed).
#
# Overridable env: KERNEL DTB RAMDISK OUT MKBOOTIMG CMDLINE
set -euo pipefail

cd "$(dirname "$0")/../.."

KERNEL="${KERNEL:-build/phoenix/fg12.bin}"
DTB="${DTB:-stock/dtb}"
RAMDISK="${RAMDISK:-}"
OUT="${OUT:-build/phoenix/fg12_boot.img}"
MKBOOTIMG="${MKBOOTIMG:-mkbootimg}"
CMDLINE="${CMDLINE:-androidboot.hardware=qcom}"

die() { echo "error: $*" >&2; exit 1; }

command -v "$MKBOOTIMG" >/dev/null 2>&1 || die "mkbootimg not found (set MKBOOTIMG=/path/to/mkbootimg.py)"
[ -f "$KERNEL" ] || die "$KERNEL missing - run: make BOARD=phoenix"
[ -f "$DTB" ]    || die "$DTB missing - extract it from the stock boot.img (see header of this script)"

# ABL only accepts the kernel if the ARM64 Image magic sits at offset 0x38.
magic="$(od -A n -t x1 -j 56 -N 4 "$KERNEL" | tr -d ' \n')"
[ "$magic" = "41524d64" ] || die "$KERNEL has no ARM64 Image header (magic at 0x38 is '$magic')"

args=(
  --kernel "$KERNEL"
  --dtb "$DTB"
  --header_version 2
  --pagesize 4096
  --base 0x00000000
  --kernel_offset 0x00008000
  --ramdisk_offset 0x01000000
  --tags_offset 0x00000100
  --dtb_offset 0x01f00000
  --cmdline "$CMDLINE"
  -o "$OUT"
)
if [ -n "$RAMDISK" ]; then
  [ -f "$RAMDISK" ] || die "RAMDISK=$RAMDISK not found"
  args+=(--ramdisk "$RAMDISK")
fi

mkdir -p "$(dirname "$OUT")"
"$MKBOOTIMG" "${args[@]}"

echo "built $OUT ($(wc -c < "$OUT") bytes)"
echo "test (RAM only, nothing is flashed):  fastboot boot $OUT"
