# Xiaomi phoenix (Redmi K30 4G / POCO X2, Snapdragon 730G / SM7150).
#
# BOARD_ARCHS : CPU architectures this board can be built for (first = default)
# LOAD_ADDR   : link/load address handed to the linker (DRAM base + text_offset)
# BOARD_FILES : sources in boards/phoenix/
# BOARD_IMG   : script run by `make img` (packs a fastboot-bootable image)
# BOARD_DEFS  : extra compiler definitions, e.g. -DPHOENIX_FB_SIGNAL=1

BOARD_ARCHS := aarch64
LOAD_ADDR   := 0x80080000
BOARD_FILES := board.c signal.c fb.c spmi.c pmic.c usb_dwc3.c
BOARD_IMG   := boards/phoenix/mkimg.sh
BOARD_DEFS  := -DPHOENIX_USB_CONSOLE=1 -Ibuild/phoenix
