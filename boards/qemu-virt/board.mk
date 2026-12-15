# QEMU "virt" machine (development / CI target). See boards/phoenix/board.mk
# for the meaning of each variable.

BOARD_ARCHS := aarch64
LOAD_ADDR   := 0x40080000
BOARD_FILES := board.c uart_pl011.c
BOARD_RUN   := boards/qemu-virt/run.sh
BOARD_DEFS  :=
