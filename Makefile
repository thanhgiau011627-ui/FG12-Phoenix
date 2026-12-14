# Usage:
#   make                  build for QEMU virt   -> build/fg12.{elf,bin}
#   make PLATFORM=phoenix build for Redmi K30 4G / POCO X2 (phoenix, SM7150) -> build/phoenix/fg12.{elf,bin}
#   make run              run the QEMU build
#   make img              pack build/fg12_boot.img for `fastboot boot` (phoenix)

PLATFORM ?= qemu

CROSS   ?= aarch64-linux-gnu-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy

ifeq ($(PLATFORM),phoenix)
  BUILD_DIR := build/phoenix
  LOAD_ADDR := 0x80080000
  PLAT_DEFS := -DPLATFORM_PHOENIX
  PLAT_SRCS := drivers/fb.c drivers/timer.c drivers/power.c drivers/spmi.c
else ifeq ($(PLATFORM),qemu)
  BUILD_DIR := build
  LOAD_ADDR := 0x40080000
  PLAT_DEFS :=
  PLAT_SRCS := drivers/uart.c drivers/fb.c drivers/timer.c drivers/power.c
else
  $(error Unknown PLATFORM '$(PLATFORM)' (use qemu or phoenix))
endif

CFLAGS  := -ffreestanding -nostdlib -nostartfiles -Wall -Wextra -mgeneral-regs-only -O2 -Iinclude $(PLAT_DEFS)
ASFLAGS := -ffreestanding -nostdlib -nostartfiles -Wall -Wextra -mgeneral-regs-only -Iinclude $(PLAT_DEFS)
NO_RWX := $(shell $(LD) --help 2>/dev/null | grep -q no-warn-rwx-segments && echo --no-warn-rwx-segments)
LDFLAGS := -T linker.ld -nostdlib $(NO_RWX) --defsym=LOAD_ADDR=$(LOAD_ADDR)

ASM_SRCS := arch/aarch64/boot.S arch/aarch64/vectors.S
C_SRCS   := $(PLAT_SRCS) kernel/exception.c kernel/main.c

# The phoenix target has no PL011; kernel/main.c only calls uart_* on qemu.
OBJS := $(patsubst %.S,$(BUILD_DIR)/%.o,$(ASM_SRCS)) \
        $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SRCS))

ELF := $(BUILD_DIR)/fg12.elf
BIN := $(BUILD_DIR)/fg12.bin

.PHONY: all run img clean

all: $(BIN)

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(ELF): $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	./scripts/run_qemu.sh

img:
	$(MAKE) PLATFORM=phoenix all
	bash scripts/mkbootimg_phoenix.sh

clean:
	rm -rf build
