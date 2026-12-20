#!/usr/bin/env bash
# Extract the device tree of YOUR OWN phoenix firmware into stock/ (git-ignored).
#
# Android's boot image carries one blob made of many concatenated DTBs, one per
# SoC/board variant; the bootloader picks the matching one at boot. This reads
# that blob out of a boot image (header v2), splits it, finds the entry whose
# `compatible` contains MATCH exactly, and writes it plus its decompiled source.
#
#   scripts/extract_stock.sh [--boot-img stock/boot.img] [--dtb stock/dtb]
#                            [--match qcom,sdmmagpie] [--out stock]
#
# With --boot-img the DTB blob is read straight from the image (no AOSP tools
# needed) and written to OUT/dtb; an existing, different OUT/dtb is kept as
# OUT/dtb.prev. Without it, --dtb names a blob you already have.
# Needs: dtc, python3.
set -euo pipefail

cd "$(dirname "$0")/.."

BOOT_IMG=""
DTB="stock/dtb"
MATCH="qcom,sdmmagpie"
OUT="stock"

usage() { sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }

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

python3 - "$BOOT_IMG" "$DTB" "$MATCH" "$OUT" <<'PY'
import hashlib, os, re, struct, subprocess, sys

boot_img, src, match, out = sys.argv[1:5]
MAGIC = b"\xd0\x0d\xfe\xed"


def sha(b):
    return hashlib.sha256(b).hexdigest()


def die(msg):
    sys.exit("error: " + msg)


def scan(data):
    """Yield (offset, size) of every plausible DTB concatenated in data."""
    pos = 0
    while True:
        i = data.find(MAGIC, pos)
        if i < 0:
            return
        size = struct.unpack(">I", data[i + 4:i + 8])[0] if i + 8 <= len(data) else 0
        if size < 40 or i + size > len(data):     # a magic-looking byte run, not a DTB
            pos = i + 1
            continue
        yield i, size
        pos = i + size


def dtb_from_bootimg(path):
    """Return the DTB blob of an Android boot image header v2."""
    size_total = os.path.getsize(path)
    with open(path, "rb") as f:
        hdr = f.read(1664)
        if hdr[:8] != b"ANDROID!":
            die("%s is not an Android boot image (no ANDROID! magic)" % path)
        version = struct.unpack("<I", hdr[40:44])[0]
        if version >= 3:
            die("boot image header v%d keeps the DTB in vendor_boot, not here" % version)
        if version < 2:
            die("boot image header v%d has no DTB section" % version)

        # kernel_size@8, ramdisk_size@16, second_size@24, page_size@36 (addresses in between)
        kernel, ramdisk, second, page = struct.unpack("<IxxxxIxxxxIxxxxxxxxI", hdr[8:40])
        recovery_dtbo, = struct.unpack("<I", hdr[1632:1636])
        dtb_size, = struct.unpack("<I", hdr[1648:1652])
        if page < 2048 or page & (page - 1):
            die("implausible page size %d" % page)

        def pages(n):
            return (n + page - 1) // page

        off = page * (1 + pages(kernel) + pages(ramdisk) + pages(second) + pages(recovery_dtbo))
        print("boot image: header v%d, page %d, kernel %d, ramdisk %d, dtb %d bytes at 0x%x"
              % (version, page, kernel, ramdisk, dtb_size, off))

        if 0 < dtb_size and off + dtb_size <= size_total:
            f.seek(off)
            blob = f.read(dtb_size)
            if blob[:4] == MAGIC and any(True for _ in scan(blob)):
                return blob
        print("warning: header fields do not point at a device tree; scanning the whole image")
        f.seek(0)
        data = f.read()

    # Group DTBs that follow each other (a gap of up to one page is padding) and
    # keep the biggest group: that is the blob, not a stray magic in the kernel.
    groups = []
    for i, s_ in scan(data):
        if groups and i - groups[-1][1] <= 4096:
            groups[-1][1] = i + s_
        else:
            groups.append([i, i + s_])
    if not groups:
        die("no device tree found in %s" % path)
    start, end = max(groups, key=lambda g: g[1] - g[0])
    return data[start:end]


if boot_img:
    blob = dtb_from_bootimg(boot_img)
    dest = os.path.join(out, "dtb")
    if os.path.exists(dest) and open(dest, "rb").read() != blob:
        os.replace(dest, dest + ".prev")
        print("note: existing %s differs; kept as %s.prev" % (dest, dest))
    open(dest, "wb").write(blob)
    src = dest

data = open(src, "rb").read()
parts_dir = os.path.join(out, "dtbs")
os.makedirs(parts_dir, exist_ok=True)


def dts_of(blob_path):
    r = subprocess.run(["dtc", "-q", "-I", "dtb", "-O", "dts", blob_path],
                       capture_output=True, text=True)
    return r.stdout


parts = []
for i, size in scan(data):
    blob = data[i:i + size]
    path = os.path.join(parts_dir, "%02d.dtb" % len(parts))
    open(path, "wb").write(blob)
    text = dts_of(path)
    model = re.search(r'model = "([^"]*)"', text)
    compat = re.search(r'compatible = ([^;]*);', text)
    compat = re.findall(r'"([^"]*)"', compat.group(1)) if compat else []
    parts.append(dict(index=len(parts), offset=i, size=size, blob=blob,
                      model=model.group(1) if model else "-", compat=compat))

if not parts:
    die("no device tree found in %s" % src)

print("input: %s  sha256 %s" % (src, sha(data)))
print("found %d device tree(s):" % len(parts))
for p in parts:
    print("  %02d  offset 0x%x  %7d bytes  %s  [%s]"
          % (p["index"], p["offset"], p["size"], p["model"], ", ".join(p["compat"])))

hits = [p for p in parts if match in p["compat"]]
if not hits:
    die("no device tree has compatible \"%s\"" % match)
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
