CC      := aarch64-linux-gnu-gcc
LD      := aarch64-linux-gnu-ld
OBJCOPY := aarch64-linux-gnu-objcopy

BUILD_DIR := build

CFLAGS  := -ffreestanding -nostdlib -nostartfiles -Wall -Wextra -mgeneral-regs-only -O2 -Iinclude
ASFLAGS := -ffreestanding -nostdlib -nostartfiles -Wall -Wextra -mgeneral-regs-only -Iinclude
LDFLAGS := -T linker.ld -nostdlib

ASM_SRCS := arch/aarch64/boot.S
C_SRCS   := drivers/uart.c kernel/main.c

OBJS := $(patsubst %.S,$(BUILD_DIR)/%.o,$(ASM_SRCS)) \
        $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SRCS))

ELF := $(BUILD_DIR)/fg12.elf
BIN := $(BUILD_DIR)/fg12.bin

.PHONY: all run clean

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

clean:
	rm -rf $(BUILD_DIR)
