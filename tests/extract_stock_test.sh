#!/usr/bin/env bash
# Tests for scripts/extract_stock.sh on synthetic boot images. Run by `make test`.
set -euo pipefail

cd "$(dirname "$0")/.."
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT

mkdtb() {   # name compatible
    printf '/dts-v1/;\n/ { model = "Model %s"; compatible = "%s"; };\n' "$1" "$2" > "$T/$1.dts"
    dtc -q -I dts -O dtb -o "$T/$1.dtb" "$T/$1.dts"
}
mkdtb other vendor,other
mkdtb magpiep qcom,sdmmagpiep
mkdtb magpie qcom,sdmmagpie
cat "$T/other.dtb" "$T/magpiep.dtb" "$T/magpie.dtb" > "$T/blob"

# Build a header-v2 boot image: <version> <page> <dtb_size override or "" > <out>
python3 - "$T" <<'PY'
import struct, sys
T = sys.argv[1]
blob = open(T + "/blob", "rb").read()
page = 4096

def pad(b):
    return b + b"\0" * (-len(b) % page)

def image(version, dtb_size=None, ramdisk=b"R" * 5000):
    kernel = b"K" * 10000
    hdr = bytearray(page)
    hdr[0:8] = b"ANDROID!"
    struct.pack_into("<I", hdr, 8, len(kernel))
    struct.pack_into("<I", hdr, 16, len(ramdisk))
    struct.pack_into("<I", hdr, 24, 0)
    struct.pack_into("<I", hdr, 36, page)
    struct.pack_into("<I", hdr, 40, version)
    struct.pack_into("<I", hdr, 1632, 0)
    struct.pack_into("<I", hdr, 1648, len(blob) if dtb_size is None else dtb_size)
    return bytes(hdr) + pad(kernel) + pad(ramdisk) + pad(blob)

open(T + "/good.img", "wb").write(image(2))
open(T + "/badhdr.img", "wb").write(image(2, dtb_size=7))     # header lies, scan must save us
open(T + "/v3.img", "wb").write(image(3))
open(T + "/v1.img", "wb").write(image(1))
open(T + "/notimg.img", "wb").write(b"hello" * 100)
PY

run() { scripts/extract_stock.sh "$@" 2>&1; }

# 1. a well-formed v2 image yields exactly the sdmmagpie tree
out="$(run --boot-img "$T/good.img" --out "$T/o1")"
cmp "$T/o1/dtb" "$T/blob"
cmp "$T/o1/phoenix.dtb" "$T/magpie.dtb"
grep -q "header v2" <<<"$out"

# 2. an existing, different OUT/dtb is preserved as dtb.prev
mkdir -p "$T/o2" && echo old > "$T/o2/dtb"
run --boot-img "$T/good.img" --out "$T/o2" >/dev/null
cmp "$T/o2/dtb" "$T/blob"
grep -q old "$T/o2/dtb.prev"

# 3. a lying header falls back to scanning and still finds the tree
out="$(run --boot-img "$T/badhdr.img" --out "$T/o3")"
grep -q "scanning the whole image" <<<"$out"
cmp "$T/o3/phoenix.dtb" "$T/magpie.dtb"

# 4. unsupported / invalid images are rejected with a clear error
for img in v3 v1 notimg; do
    if run --boot-img "$T/$img.img" --out "$T/o4" >"$T/log" 2>&1; then
        echo "FAIL: $img.img was accepted"; exit 1
    fi
    grep -q '^error:' "$T/log" || { echo "FAIL: no error message for $img.img"; cat "$T/log"; exit 1; }
done

# 5. a blob with no matching entry fails
if run --dtb "$T/blob" --out "$T/o5" --match no,such >/dev/null 2>&1; then
    echo "FAIL: missing match was accepted"; exit 1
fi

echo "extract_stock: ok"
