# FG#12 Phoenix - top-level build.
#
#   make                       QEMU virt build        -> build/qemu-virt/fg12.{elf,bin}
#   make BOARD=phoenix         Redmi K30 4G / POCO X2 -> build/phoenix/fg12.{elf,bin}
#   make run                   run the QEMU build
#   make img                   build phoenix + pack build/phoenix/fg12_boot.img
#   make check-layers          verify the arch/boards/kernel separation rules
#   make clean
#
# Selection variables:
#   BOARD  board directory under boards/   (default: qemu-virt; `make img` implies phoenix)
#   ARCH   CPU architecture under arch/    (default: first entry of BOARD_ARCHS)
#   SOC    optional SoC directory under soc/ (normally set by boards/<BOARD>/board.mk)
#   CROSS_COMPILE  toolchain prefix        (default comes from arch/<ARCH>/arch.mk)
#
# Layer rules (enforced by include paths and scripts/check_layers.sh):
#   kernel/  sees include/ only
#   arch/    sees include/ and its own arch/<ARCH>/
#   soc/     sees include/ and its own soc/<SOC>/
#   boards/  sees include/, its own boards/<BOARD>/ and soc/<SOC>/

# ---- board / arch selection -------------------------------------------------

ifneq ($(filter img,$(MAKECMDGOALS)),)
BOARD ?= phoenix
endif

# Backward compatibility with the old PLATFORM=qemu|phoenix switch.
ifdef PLATFORM
$(warning PLATFORM= is deprecated, use BOARD= (qemu -> qemu-virt))
BOARD := $(if $(filter qemu,$(PLATFORM)),qemu-virt,$(PLATFORM))
endif

BOARD ?= qemu-virt

AVAILABLE_BOARDS := $(sort $(notdir $(patsubst %/,%,$(dir $(wildcard boards/*/board.mk)))))
ifeq ($(wildcard boards/$(BOARD)/board.mk),)
$(error Unknown BOARD '$(BOARD)' (available: $(AVAILABLE_BOARDS)))
endif

include boards/$(BOARD)/board.mk

ARCH ?= $(firstword $(BOARD_ARCHS))
ifeq ($(filter $(ARCH),$(BOARD_ARCHS)),)
$(error BOARD=$(BOARD) does not support ARCH=$(ARCH) (supported: $(BOARD_ARCHS)))
endif
ifeq ($(wildcard arch/$(ARCH)/arch.mk),)
$(error No arch/$(ARCH)/arch.mk)
endif

include arch/$(ARCH)/arch.mk

# Optional SoC layer: set `SOC := <name>` in board.mk and provide soc/<name>/soc.mk
# defining SOC_FILES (sources in soc/<name>/).
ifneq ($(SOC),)
include soc/$(SOC)/soc.mk
endif

# ---- toolchain --------------------------------------------------------------

CC      := $(CROSS_COMPILE)gcc
LD      := $(CROSS_COMPILE)ld
OBJCOPY := $(CROSS_COMPILE)objcopy

OUT := build/$(BOARD)

# -fno-tree-loop-distribute-patterns: never turn our own byte loops into calls
# to memset/memcpy (which would recurse inside kernel/compiler_rt.c).
COMMON_FLAGS := -ffreestanding -nostdlib -nostartfiles -Wall -Wextra -O2 \
                -fno-tree-loop-distribute-patterns \
                $(ARCH_CFLAGS) $(BOARD_DEFS) -MMD -MP
CFLAGS  := $(COMMON_FLAGS)
ASFLAGS := $(COMMON_FLAGS)

NO_RWX  := $(shell $(LD) --help 2>/dev/null | grep -q no-warn-rwx-segments && echo --no-warn-rwx-segments)
LDFLAGS := -T $(ARCH_LDSCRIPT) -nostdlib $(NO_RWX) --defsym=LOAD_ADDR=$(LOAD_ADDR)

# ---- sources ----------------------------------------------------------------

KERNEL_FILES := main.c console.c dtb.c panic.c kstring.c fdt.c memmap.c compiler_rt.c

KERNEL_SRCS := $(addprefix kernel/,$(KERNEL_FILES))
ARCH_SRCS   := $(addprefix arch/$(ARCH)/,$(ARCH_FILES))
BOARD_SRCS  := $(addprefix boards/$(BOARD)/,$(BOARD_FILES))
SOC_SRCS    := $(addprefix soc/$(SOC)/,$(SOC_FILES))

to_obj = $(patsubst %.S,$(OUT)/%.o,$(patsubst %.c,$(OUT)/%.o,$(1)))

KERNEL_OBJS := $(call to_obj,$(KERNEL_SRCS))
ARCH_OBJS   := $(call to_obj,$(ARCH_SRCS))
BOARD_OBJS  := $(call to_obj,$(BOARD_SRCS))
SOC_OBJS    := $(call to_obj,$(SOC_SRCS))
OBJS        := $(ARCH_OBJS) $(SOC_OBJS) $(BOARD_OBJS) $(KERNEL_OBJS)

# Per-layer include paths: this is what keeps kernel/ blind to arch/board/soc headers.
SOC_INC := $(if $(SOC),-Isoc/$(SOC))

$(KERNEL_OBJS): INC := -Iinclude
$(ARCH_OBJS):   INC := -Iinclude -Iarch/$(ARCH)
$(SOC_OBJS):    INC := -Iinclude $(SOC_INC)
$(BOARD_OBJS):  INC := -Iinclude -Iboards/$(BOARD) $(SOC_INC)

ELF := $(OUT)/fg12.elf
BIN := $(OUT)/fg12.bin

.PHONY: all run img check-layers test test-qemu clean

all: check-layers $(BIN)

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(ELF): $(OBJS) $(ARCH_LDSCRIPT)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(OUT)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) $(INC) -c $< -o $@

$(OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

check-layers:
	@bash scripts/check_layers.sh

run: all
	@test -n "$(BOARD_RUN)" || { echo "BOARD=$(BOARD) has no run script"; exit 1; }
	BUILD_DIR=$(OUT) bash $(BOARD_RUN)

img: all
	@test -n "$(BOARD_IMG)" || { echo "BOARD=$(BOARD) has no image packer"; exit 1; }
	BUILD_DIR=$(OUT) bash $(BOARD_IMG)

# Host-side unit tests for the portable kernel code (needs dtc and a host cc;
# built with ASan/UBSan unless TEST_SAN is overridden).
HOSTCC   ?= cc
TEST_SAN ?= -fsanitize=address,undefined -fno-sanitize-recover=undefined
TEST_DIR := build/tests

test:
	@command -v dtc >/dev/null || { echo "make test needs dtc (apt install device-tree-compiler)"; exit 1; }
	@mkdir -p $(TEST_DIR)
	@for f in tests/fixtures/*.dts; do \
	    dtc -q -I dts -O dtb -o $(TEST_DIR)/$$(basename $$f .dts).dtb $$f || exit 1; \
	done
	$(HOSTCC) -std=gnu11 -g -O1 -Wall -Wextra $(TEST_SAN) -Iinclude \
	    -o $(TEST_DIR)/test_fdt tests/test_fdt.c kernel/fdt.c kernel/kstring.c
	$(TEST_DIR)/test_fdt $(TEST_DIR)
	@bash tests/extract_stock_test.sh

# Boot the QEMU build and check what the kernel prints about the memory map.
test-qemu:
	@bash tests/qemu_boot.sh

clean:
	rm -rf build

-include $(OBJS:.o=.d)
