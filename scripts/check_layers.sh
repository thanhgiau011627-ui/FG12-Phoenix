#!/usr/bin/env bash
# Enforce the architecture layering rules (see docs/ARCHITECTURE.md):
#
#   kernel/, include/kernel/, include/hal/, include/types.h
#     - no inline assembly
#     - no hardware-address literals (0x with 6+ hex digits) unless the line
#       carries a `LAYER_OK` marker with a reason (format constants, not addresses)
#     - no references to arch/, boards/ or soc/ paths, no board-name macros
#   arch/, soc/
#     - must not include anything from boards/
#
# Include paths enforce the same rules at compile time; this script catches
# what the compiler cannot (inline asm, magic addresses).
set -euo pipefail

cd "$(dirname "$0")/.."

fail=0
report() { echo "layer violation: $1" >&2; fail=1; }

portable=(kernel include/kernel include/hal include/types.h)

if hits=$(grep -rnE '__asm__|__asm\b|\basm +volatile' "${portable[@]}" 2>/dev/null); then
    report "inline assembly outside arch/:"; echo "$hits" >&2
fi

if hits=$(grep -rnE '0x[0-9a-fA-F]{6,}' "${portable[@]}" 2>/dev/null | grep -v 'LAYER_OK'); then
    report "hardware-address literal outside boards/ or soc/ (add LAYER_OK: <reason> if it is a format constant):"
    echo "$hits" >&2
fi

if hits=$(grep -rnE '#\s*include\s*"(arch|boards|soc)/|\bPLATFORM_|\bBOARD_[A-Z]|#\s*if(n?def)?\s+.*(PHOENIX|QEMU)' "${portable[@]}" 2>/dev/null); then
    report "board/arch/soc reference in portable code:"; echo "$hits" >&2
fi

if [ -d soc ] && hits=$(grep -rnE '#\s*include\s*"(boards/|\.\./boards)' arch soc 2>/dev/null); then
    report "arch/ or soc/ includes board code:"; echo "$hits" >&2
fi

if [ "$fail" -ne 0 ]; then
    exit 1
fi
echo "layers: ok"
