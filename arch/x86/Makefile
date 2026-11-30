# Copyright 2026 veyne.
# SPDX-License-Identifier: Apache-2.0

JLOS_BITS := $(BITS)

OBJTREE_SUFFIX := _$(JLOS_BITS)

objtree := out/x86$(OBJTREE_SUFFIX)

ifeq ($(JLOS_BITS),64)
  ARCH_DEFINE  := -DCONFIG_X86_64
  ARCH_CFLAGS  := -m64 -mcmodel=kernel -mno-red-zone -mgeneral-regs-only
  ARCH_LDFLAGS := -m elf_x86_64
  JLOS_COMPDB_TARGET := --target=x86_64-none-elf
  TARGET_NAME  := johnkernel-x86_64.bin
  QEMU_SYSTEM  := $(if $(wildcard $(HOME)/qemu-x86/bin/qemu-system-x86_64),$(HOME)/qemu-x86/bin/qemu-system-x86_64,qemu-system-x86_64)
else ifeq ($(JLOS_BITS),32)
  ARCH_DEFINE  := -DCONFIG_X86_32
  ARCH_CFLAGS  := -m32 -mno-sse -mno-mmx -mno-sse2 -mno-3dnow -mno-avx
  ARCH_LDFLAGS := -m elf_i386
  JLOS_COMPDB_TARGET := --target=i386-none-elf
  TARGET_NAME  := johnkernel-x86_32.bin
  QEMU_SYSTEM  := $(if $(wildcard $(HOME)/qemu-x86/bin/qemu-system-i386),$(HOME)/qemu-x86/bin/qemu-system-i386,qemu-system-i386)
else
  $(error not support x86 bit width: BITS=$(BITS), you can select 32/64)
endif

TARGET_BIN   := $(objtree)/$(TARGET_NAME)
TARGET_ISO   := $(objtree)/johnkernel-x86_$(JLOS_BITS).iso

ARCH_AFLAGS :=
LDSCRIPT    := arch/x86/linker.lds.S

EXTRA_TARGETS := $(TARGET_ISO)
ifeq ($(BUILD_DISK),1)
  EXTRA_TARGETS += disk
endif

$(TARGET_ISO): $(TARGET_BIN)
	@mkdir -p $(@D)
	@rm -rf $(objtree)/iso
	@mkdir -p $(objtree)/iso/boot/grub
	@cp $(TARGET_BIN) $(objtree)/iso/boot/$(TARGET_NAME)
	@echo 'set timeout=0' > $(objtree)/iso/boot/grub/grub.cfg
	@echo 'set default=0' >> $(objtree)/iso/boot/grub/grub.cfg
	@echo '' >> $(objtree)/iso/boot/grub/grub.cfg
	@echo 'menuentry "johnlove operating system" {' >> $(objtree)/iso/boot/grub/grub.cfg
	@echo '  multiboot /boot/$(TARGET_NAME)' >> $(objtree)/iso/boot/grub/grub.cfg
	@echo '  boot' >> $(objtree)/iso/boot/grub/grub.cfg
	@echo '}' >> $(objtree)/iso/boot/grub/grub.cfg
	@grub-mkrescue --output=$(TARGET_ISO) $(objtree)/iso
	@rm -rf $(objtree)/iso

DISK_IMG := $(objtree)/disk.vmdk

.PHONY: disk
disk:
	@$(MAKE) -C jlcy disk ARCH=x86 BITS=$(JLOS_BITS) DISK_DIR=../$(objtree)

.PHONY: run
run: $(TARGET_ISO) disk
	$(QEMU_SYSTEM) -m 1024 -smp 4 -cpu max -boot d -cdrom $(TARGET_ISO) \
		-drive if=ide,file=$(DISK_IMG),format=vmdk \
		-netdev user,id=n0 -device pcnet,netdev=n0,romfile= \
		-display none -monitor none -serial file:$(objtree)/serial.log