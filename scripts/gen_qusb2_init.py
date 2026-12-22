#!/usr/bin/env python3
"""Generate qusb2_init.h from qcom,qusb-phy-init-seq in the stock DTS.

The DTS stores <value offset> pairs; the header stores { offset, value }.
The output stays in build/ and must not be committed.
"""
import os
import re
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: gen_qusb2_init.py <phoenix.dts> <out.h>")
    src, out = sys.argv[1:]
    if not os.path.isfile(src):
        sys.exit(f"error: {src} not found; run scripts/extract_stock.sh first")
    with open(src, encoding="utf-8", errors="replace") as f:
        found = re.findall(r"qcom,qusb-phy-init-seq\s*=\s*<([^>]*)>", f.read())
    seqs = {tuple(int(x, 0) for x in s.split()) for s in found}
    if len(seqs) != 1:
        sys.exit(f"error: expected one qusb init sequence in {src}, got {len(seqs)}")
    cells = seqs.pop()
    if not cells or len(cells) % 2:
        sys.exit("error: init sequence is empty or has an odd number of cells")
    pairs = list(zip(cells[1::2], cells[0::2]))
    if any(off >= 0x400 or val > 0xff for off, val in pairs):
        sys.exit("error: offset or value out of range for the QUSB2 PHY")
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    with open(out, "w") as f:
        f.write("/* Auto-generated from stock/phoenix.dts (git-ignored, in build/). */\n")
        f.write("static const uint16_t g_qusb2_init_seq[][2] = {\n")
        f.writelines(f"    {{ 0x{o:03x}U, 0x{v:02x}U }},\n" for o, v in pairs)
        f.write("};\n")


if __name__ == "__main__":
    main()
