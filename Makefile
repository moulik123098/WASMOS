# WasmOS top-level Makefile.
LLVM_BIN ?= /opt/homebrew/opt/llvm/bin
LLD      ?= /opt/homebrew/bin/ld.lld
CC       := $(LLVM_BIN)/clang
OBJDUMP  := $(LLVM_BIN)/llvm-objdump
TEST     ?=
BUILD    := build$(if $(TEST),-$(TEST))

# rv64imac/lp64: 64-bit, integer, mul/div, atomics, compressed; no FPU yet.
# medany: code may live anywhere (our RAM is at 0x80000000, above 2 GiB).
# -mno-relax: no gp-relative linker relaxation (we never initialise gp).
ARCHFLAGS := --target=riscv64-unknown-elf -march=rv64imac -mabi=lp64 -mcmodel=medany -mno-relax
CFLAGS    := $(ARCHFLAGS) -std=c11 -O2 -g -Wall -Wextra -Werror \
             -ffreestanding -fno-builtin -fno-pic -fno-stack-protector \
             -Ikernel/include $(if $(TEST),-DTEST_$(shell echo $(TEST) | tr a-z A-Z))
LDFLAGS   := -nostdlib -T kernel/arch/riscv/kernel.ld -Map=$(BUILD)/kernel.map

SRCS := kernel/arch/riscv/entry.S kernel/arch/riscv/uart.c \
        kernel/arch/riscv/shutdown.c kernel/core/main.c \
        kernel/core/log.c kernel/core/panic.c
OBJS := $(patsubst %,$(BUILD)/%.o,$(SRCS))

.PHONY: all run test-qemu check-env clean disasm
all: $(BUILD)/kernel.elf

$(BUILD)/%.o: %
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJS) kernel/arch/riscv/kernel.ld
	$(LLD) $(LDFLAGS) $(OBJS) -o $@

run: all
	./scripts/run-qemu.sh $(BUILD)/kernel.elf

test-qemu:
	$(MAKE) all
	$(MAKE) all TEST=panic
	./tests/qemu/run.sh

disasm: all
	$(OBJDUMP) -d $(BUILD)/kernel.elf | head -60

check-env:
	@./scripts/check-env.sh

clean:
	rm -rf build build-*
