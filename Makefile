# Ox17 - Makefile
#   make       : build kernel + ảnh đĩa ox17.img
#   make run   : chạy trong QEMU (boot BIOS)
#   make debug : chạy QEMU, dừng chờ client GDB kết nối ở localhost:1234
#   make clean : xoá file build
#


ARCH := x86_64
CC := clang
LD := ld.lld

# Cờ riêng của kiến trúc x86_64
ARCH_CFLAGS := --target=x86_64-unknown-none-elf \
               -m64 -march=x86-64 -mno-80387 -mno-mmx -mno-sse -mno-sse2 \
               -mno-red-zone -mcmodel=kernel
LINKER_SCRIPT := arch/$(ARCH)/linker.ld

CFLAGS := $(ARCH_CFLAGS) \
          -std=gnu23 -O0 -g -Wall -Wextra \
          -I. -Iarch/$(ARCH)/include \
          -ffreestanding -fno-stack-protector -fno-stack-check \
          -fno-PIC -fno-pie -fno-lto -fno-omit-frame-pointer \
          -fno-strict-aliasing

LDFLAGS := -static -z max-page-size=0x1000 -T $(LINKER_SCRIPT)

# Every .c and .S file of each layer, subdirectories included
SRCS := $(sort $(shell find kernel \
                            arch/$(ARCH) \
                            drivers \
                            boot \
                            -type f \( -name '*.c' -o -name '*.S' \)))
OBJS := $(addprefix build/,$(addsuffix .o,$(basename $(SRCS))))

OX17_IMAGE   := ox17.img
BUILD_DIR   := build
KERNEL_ELF  := $(BUILD_DIR)/kernel.elf
LIMINE_TOOL := $(BUILD_DIR)/limine-tool

.PHONY: all run debug clean

all: $(OX17_IMAGE)

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL_ELF): $(OBJS) $(LINKER_SCRIPT)
	$(LD) $(LDFLAGS) $(OBJS) -o $@

$(LIMINE_TOOL): limine/limine.c
	$(CC) -O0 -std=c99 $< -o $@

$(OX17_IMAGE): $(KERNEL_ELF) limine.conf $(LIMINE_TOOL)
	rm -f $@
	dd if=/dev/zero of=$@ bs=1M count=64 status=none
	echo 'start=2048, type=0c, bootable' | sfdisk --quiet $@
	mformat -i $@@@1M -F ::
	mmd -i $@@@1M ::/boot ::/boot/limine
	mcopy -i $@@@1M $(KERNEL_ELF) ::/boot/kernel.elf
	mcopy -i $@@@1M limine.conf limine/limine-bios.sys ::/boot/limine/
	./$(LIMINE_TOOL) bios-install $@

run: $(OX17_IMAGE)
	qemu-system-x86_64 -M q35 -m 256M -cpu qemu64,+x2apic -smp 2 \
		-drive format=raw,file=$(OX17_IMAGE) \
		-serial stdio -no-reboot -display none

# QEMU waits for a GDB client on localhost:1234 (-s) and does not start the
# CPU until the client continues (-S)
debug: $(OX17_IMAGE)
	qemu-system-x86_64 -M q35 -m 256M -cpu qemu64,+x2apic -smp 1 \
		-drive format=raw,file=$(OX17_IMAGE) \
		-serial stdio -no-reboot -no-shutdown -s -S

clean:
	rm -rf build $(IMAGE) $(LIMINE_TOOL)
