#!/usr/bin/env bash
# Extract the device tree of YOUR OWN phoenix firmware into stock/ (git-ignored).
#
# Android's boot image carries one blob made of many concatenated DTBs, one per
# SoC/board variant; the bootloader picks the matching one at boot. This splits
# the blob, finds the entry whose `compatible` contains MATCH exactly, and
# writes it (and its decompiled source) next to the original.
#
#   scripts/extract_stock.sh [--boot-img stock/boot.img] [--dtb stock/dtb]
#                            [--match qcom,sdmmagpie] [--out stock]
#
# With --boot-img the blob is first taken out of the image with
# unpack_bootimg (AOSP tool, must be in PATH). Needs: dtc, python3.
set -euo pipefail

cd "$(dirname "$0")/.."

BOOT_IMG=""
DTB="stock/dtb"
MATCH="qcom,sdmmagpie"
OUT="stock"

usage() { sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }

while [ $# -gt 0 ]; do
    case "$1" in
        --boot-img) BOOT_IMG="${2:?missing value}"; shift 2 ;;
        --dtb)      DTB="${2:?missing value}"; shift 2 ;;
        --match)    MATCH="${2:?missing value}"; shift 2 ;;
        --out)      OUT="${2:?missing value}"; shift 2 ;;
        -h|--help)  usage 0 ;;
        *)          echo "unknown option: $1" >&2; usage 1 ;;
    esac
done

command -v dtc >/dev/null     || { echo "error: dtc not found (apt install device-tree-compiler)" >&2; exit 1; }
command -v python3 >/dev/null || { echo "error: python3 not found" >&2; exit 1; }

mkdir -p "$OUT"

if [ -n "$BOOT_IMG" ]; then
    command -v unpack_bootimg >/dev/null || { echo "error: unpack_bootimg not found (AOSP mkbootimg tools)" >&2; exit 1; }
    [ -f "$BOOT_IMG" ] || { echo "error: $BOOT_IMG not found" >&2; exit 1; }
    unpack_bootimg --boot_img "$BOOT_IMG" --out "$OUT/unpacked" >/dev/null
    cp "$OUT/unpacked/dtb" "$OUT/dtb"
    DTB="$OUT/dtb"
fi

[ -f "$DTB" ] || { echo "error: $DTB not found (use --boot-img or --dtb)" >&2; exit 1; }

python3 - "$DTB" "$MATCH" "$OUT" <<'PY'
import hashlib, os, re, struct, subprocess, sys

src, match, out = sys.argv[1:4]
data = open(src, "rb").read()
magic = b"\xd0\x0d\xfe\xed"
parts_dir = os.path.join(out, "dtbs")
os.makedirs(parts_dir, exist_ok=True)

def sha(b):
    return hashlib.sha256(b).hexdigest()

def dts_of(blob_path):
    r = subprocess.run(["dtc", "-q", "-I", "dtb", "-O", "dts", blob_path],
                       capture_output=True, text=True)
    return r.stdout

parts, pos = [], 0
while True:
    i = data.find(magic, pos)
    if i < 0:
        break
    size = struct.unpack(">I", data[i + 4:i + 8])[0]
    if size < 40 or i + size > len(data):     # a magic-looking byte run, not a DTB
        pos = i + 1
        continue
    blob = data[i:i + size]
    path = os.path.join(parts_dir, "%02d.dtb" % len(parts))
    open(path, "wb").write(blob)
    text = dts_of(path)
    model = re.search(r'model = "([^"]*)"', text)
    compat = re.search(r'compatible = ([^;]*);', text)
    compat = re.findall(r'"([^"]*)"', compat.group(1)) if compat else []
    parts.append(dict(index=len(parts), offset=i, size=size, path=path, blob=blob,
                      model=model.group(1) if model else "-", compat=compat))
    pos = i + size

if not parts:
    sys.exit("error: no device tree found in %s" % src)

print("input: %s  sha256 %s" % (src, sha(data)))
print("found %d device tree(s):" % len(parts))
for p in parts:
    print("  %02d  offset 0x%x  %7d bytes  %s  [%s]"
          % (p["index"], p["offset"], p["size"], p["model"], ", ".join(p["compat"])))

hits = [p for p in parts if match in p["compat"]]
if not hits:
    sys.exit("error: no device tree has compatible \"%s\"" % match)
if len(hits) > 1:
    print("note: %d matches for \"%s\"; using the first" % (len(hits), match))

sel = hits[0]
dtb_out = os.path.join(out, "phoenix.dtb")
dts_out = os.path.join(out, "phoenix.dts")
open(dtb_out, "wb").write(sel["blob"])
open(dts_out, "w").write(dts_of(dtb_out))
print("selected #%02d (%s)" % (sel["index"], sel["model"]))
print("wrote %s  sha256 %s" % (dtb_out, sha(sel["blob"])))
print("wrote %s" % dts_out)
PY
