#
# Copyright 2026, UNSW
#
# SPDX-License-Identifier: BSD-2-Clause
#

MICROKIT_TOOL ?= $(MICROKIT_SDK)/bin/microkit

BOARD_DIR := $(MICROKIT_SDK)/board/$(MICROKIT_BOARD)/$(MICROKIT_CONFIG)
ARCH := $(shell grep 'CONFIG_SEL4_ARCH  ' $(BOARD_DIR)/include/kernel/gen_config.h | cut -d' ' -f4)

ifeq ($(ARCH),aarch64)
else
$(error The refresh example requires an AArch64 Microkit board)
endif

SYSTEM_FILE := $(EXAMPLE_DIR)/board/$(MICROKIT_BOARD)/refresh.system
IMAGE_FILE := loader.img
REPORT_FILE := report.txt

GUEST_ENTRY := 0x40000000
GUEST_RAM_SIZE := 0x10000
REFRESH_COUNT ?= 16

SDDF_CUSTOM_LIBC := 1

vpath %.c $(LIBVMM) $(EXAMPLE_DIR)

ARCH_FLAGS := -target aarch64-none-elf -mstrict-align
CFLAGS := \
	-ffreestanding \
	-g3 -O3 -Wall -Werror \
	-Wno-unused-function \
	-DBOARD_$(MICROKIT_BOARD) \
	-DREFRESH_COUNT=$(REFRESH_COUNT) \
	-DGUEST_ENTRY=$(GUEST_ENTRY) \
	-DGUEST_RAM_SIZE=$(GUEST_RAM_SIZE) \
	-I$(BOARD_DIR)/include \
	-I$(LIBVMM)/include \
	-I$(SDDF)/include \
	-I$(SDDF)/include/sddf/util/custom_libc \
	-I$(SDDF)/include/microkit \
	-MD -MP \
	$(ARCH_FLAGS)

LDFLAGS := -L$(BOARD_DIR)/lib
LIBS := --start-group -lmicrokit -Tmicrokit.ld libvmm.a libsddf_util_debug.a --end-group

IMAGES := vmm.elf

all: $(IMAGE_FILE)

vmm.elf: vmm.o guest_image.o libvmm.a libsddf_util_debug.a
	$(LD) $(LDFLAGS) vmm.o guest_image.o $(LIBS) -o $@

guest.elf: guest.o $(EXAMPLE_DIR)/guest.ld
	$(LD) -T $(EXAMPLE_DIR)/guest.ld guest.o -o $@

guest.bin: guest.elf
	$(OBJCOPY) -O binary $< $@

guest.o: $(EXAMPLE_DIR)/guest.S
	$(CC) $(ARCH_FLAGS) -c $< -o $@

guest_image.o: $(EXAMPLE_DIR)/guest_image.S guest.bin
	$(CC) $(ARCH_FLAGS) -DGUEST_IMAGE_PATH=\"guest.bin\" \
		-c $(EXAMPLE_DIR)/guest_image.S -o $@

vmm.o: $(EXAMPLE_DIR)/vmm.c
	$(CC) $(CFLAGS) -c $< -o $@

$(IMAGE_FILE) $(REPORT_FILE): $(IMAGES) $(SYSTEM_FILE)
	$(MICROKIT_TOOL) $(SYSTEM_FILE) --search-path $(BUILD_DIR) \
		--board $(MICROKIT_BOARD) --config $(MICROKIT_CONFIG) \
		-o $(IMAGE_FILE) -r $(REPORT_FILE)

include $(LIBVMM)/vmm.mk
include $(SDDF)/util/util.mk

ifeq ($(MICROKIT_BOARD),qemu_virt_aarch64)
qemu: $(IMAGE_FILE)
	qemu-system-aarch64 \
		-machine virt,virtualization=on \
		-cpu cortex-a53 \
		-smp 4 \
		-device loader,file=$(IMAGE_FILE),addr=0x70000000,cpu-num=0 \
		-serial mon:stdio \
		-m size=2G \
		-nographic
else
qemu:
	@echo "The qemu target requires MICROKIT_BOARD=qemu_virt_aarch64"
	@false
endif

clean::
	$(RM) *.a *.bin *.d *.elf *.o $(IMAGE_FILE) $(REPORT_FILE)

clobber:: clean
