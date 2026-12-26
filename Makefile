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
             -MMD -MP -Ikernel/include -Itests/common $(if $(TEST),-DTEST_$(shell echo $(TEST) | tr a-z A-Z))
LDFLAGS   := -nostdlib -T kernel/arch/riscv/kernel.ld -Map=$(BUILD)/kernel.map

SRCS := kernel/arch/riscv/entry.S kernel/arch/riscv/uart.c \
        kernel/arch/riscv/shutdown.c kernel/core/main.c \
        kernel/core/log.c kernel/core/panic.c kernel/core/pmm.c \
        kernel/arch/riscv/trap.S kernel/arch/riscv/trap.c kernel/arch/riscv/timer.c
ifeq ($(TEST),pmm)
SRCS += kernel/core/selftest.c tests/common/pmm_tests.c
SELFTEST_DEFS := -DSELFTEST -DSELFTEST_FN=pmm_run_tests -DSELFTEST_NAME='"pmm"'
endif
ifeq ($(TEST),trap)
SRCS += kernel/core/selftest.c tests/qemu/trap_tests.c
SELFTEST_DEFS := -DSELFTEST -DSELFTEST_FN=trap_run_tests -DSELFTEST_NAME='"trap"'
endif
CFLAGS += $(SELFTEST_DEFS)
OBJS := $(patsubst %,$(BUILD)/%.o,$(SRCS))

HOSTCC ?= cc
HOSTFLAGS := -std=c11 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined -Ikernel/include

.PHONY: test-host all run test-qemu check-env clean disasm
all: $(BUILD)/kernel.elf

$(BUILD)/%.o: % Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJS) kernel/arch/riscv/kernel.ld
	$(LLD) $(LDFLAGS) $(OBJS) -o $@

run: all
	./scripts/run-qemu.sh $(BUILD)/kernel.elf

test-qemu:
	$(MAKE) all
	$(MAKE) all TEST=panic
	$(MAKE) all TEST=pmm
	$(MAKE) all TEST=trap
	./tests/qemu/run.sh

disasm: all
	$(OBJDUMP) -d $(BUILD)/kernel.elf | head -60

check-env:
	@./scripts/check-env.sh

clean:
	rm -rf build build-*

test-host:
	@mkdir -p build-host
	$(HOSTCC) $(HOSTFLAGS) tests/host/test_pmm.c tests/common/pmm_tests.c kernel/core/pmm.c -o build-host/test_pmm
	./build-host/test_pmm

-include $(OBJS:.o=.d)
