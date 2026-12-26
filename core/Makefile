BUILD_DIR := build
ISO_DIR := $(BUILD_DIR)/iso
USERLAND_BUILD_DIR := $(BUILD_DIR)/userland
KERNEL := $(BUILD_DIR)/kernel.bin
ISO := $(BUILD_DIR)/liam_os.iso
X86_64_BUILD_DIR := $(BUILD_DIR)/x86_64
X86_64_USERLAND_BUILD_DIR := $(X86_64_BUILD_DIR)/userland
X86_64_USERLAND_INIT_OBJ := $(X86_64_USERLAND_BUILD_DIR)/init.o
X86_64_USERLAND_INIT_ELF := $(X86_64_USERLAND_BUILD_DIR)/init.elf
X86_64_USERLAND_AUDIOD_OBJ := $(X86_64_USERLAND_BUILD_DIR)/audiod.o
X86_64_USERLAND_AUDIOD_ELF := $(X86_64_USERLAND_BUILD_DIR)/audiod.elf
X86_64_USERLAND_DATATEST_OBJ := $(X86_64_USERLAND_BUILD_DIR)/datatest.o
X86_64_USERLAND_DATATEST_ELF := $(X86_64_USERLAND_BUILD_DIR)/datatest.elf
X86_64_USERLAND_DEVICE_MANAGER_OBJ := $(X86_64_USERLAND_BUILD_DIR)/device-manager.o
X86_64_USERLAND_DEVICE_MANAGER_ELF := $(X86_64_USERLAND_BUILD_DIR)/device-manager.elf
X86_64_USERLAND_EVENTD_OBJ := $(X86_64_USERLAND_BUILD_DIR)/eventd.o
X86_64_USERLAND_EVENTD_ELF := $(X86_64_USERLAND_BUILD_DIR)/eventd.elf
X86_64_USERLAND_FILE_MANAGER_OBJ := $(X86_64_USERLAND_BUILD_DIR)/file-manager.o
X86_64_USERLAND_FILE_MANAGER_ELF := $(X86_64_USERLAND_BUILD_DIR)/file-manager.elf
X86_64_USERLAND_HELLO_OBJ := $(X86_64_USERLAND_BUILD_DIR)/hello.o
X86_64_USERLAND_HELLO_ELF := $(X86_64_USERLAND_BUILD_DIR)/hello.elf
X86_64_USERLAND_INPUTD_OBJ := $(X86_64_USERLAND_BUILD_DIR)/inputd.o
X86_64_USERLAND_INPUTD_ELF := $(X86_64_USERLAND_BUILD_DIR)/inputd.elf
X86_64_USERLAND_SESSIOND_OBJ := $(X86_64_USERLAND_BUILD_DIR)/sessiond.o
X86_64_USERLAND_SESSIOND_ELF := $(X86_64_USERLAND_BUILD_DIR)/sessiond.elf
X86_64_USERLAND_SETTINGS_OBJ := $(X86_64_USERLAND_BUILD_DIR)/settings.o
X86_64_USERLAND_SETTINGS_ELF := $(X86_64_USERLAND_BUILD_DIR)/settings.elf
X86_64_USERLAND_STORAGED_OBJ := $(X86_64_USERLAND_BUILD_DIR)/storaged.o
X86_64_USERLAND_STORAGED_ELF := $(X86_64_USERLAND_BUILD_DIR)/storaged.elf
X86_64_USERLAND_SYSINFO_OBJ := $(X86_64_USERLAND_BUILD_DIR)/sysinfo.o
X86_64_USERLAND_SYSINFO_ELF := $(X86_64_USERLAND_BUILD_DIR)/sysinfo.elf
X86_64_USERLAND_SYSTEM_MONITOR_OBJ := $(X86_64_USERLAND_BUILD_DIR)/system-monitor.o
X86_64_USERLAND_SYSTEM_MONITOR_ELF := $(X86_64_USERLAND_BUILD_DIR)/system-monitor.elf
X86_64_USERLAND_TERMINAL_OBJ := $(X86_64_USERLAND_BUILD_DIR)/terminal.o
X86_64_USERLAND_TERMINAL_ELF := $(X86_64_USERLAND_BUILD_DIR)/terminal.elf
X86_64_USERLAND_TEXT_EDITOR_OBJ := $(X86_64_USERLAND_BUILD_DIR)/text-editor.o
X86_64_USERLAND_TEXT_EDITOR_ELF := $(X86_64_USERLAND_BUILD_DIR)/text-editor.elf
X86_64_USERLAND_TIMED_OBJ := $(X86_64_USERLAND_BUILD_DIR)/timed.o
X86_64_USERLAND_TIMED_ELF := $(X86_64_USERLAND_BUILD_DIR)/timed.elf
X86_64_USERLAND_WINDOWD_OBJ := $(X86_64_USERLAND_BUILD_DIR)/windowd.o
X86_64_USERLAND_WINDOWD_ELF := $(X86_64_USERLAND_BUILD_DIR)/windowd.elf
X86_64_USERLAND_WINDOWD_SERVICE_OBJ := $(X86_64_USERLAND_BUILD_DIR)/windowd-service.o
X86_64_USERLAND_WINDOWD_SERVICE_ELF := $(X86_64_USERLAND_BUILD_DIR)/windowd-service.elf
X86_64_USERLAND_LINKER := userland/x86_64/linker.ld
X86_64_ISO_DIR := $(X86_64_BUILD_DIR)/iso
X86_64_EXCEPTION_TEST_ISO_DIR := $(X86_64_BUILD_DIR)/iso-exception-test
X86_64_KERNEL := $(X86_64_BUILD_DIR)/kernel.elf
X86_64_ISO := $(X86_64_BUILD_DIR)/liam_os_x86_64.iso
X86_64_USB_IMAGE := $(X86_64_BUILD_DIR)/liam_os_x86_64_usb.img
X86_64_EXCEPTION_TEST_ISO := $(X86_64_BUILD_DIR)/liam_os_x86_64_exception_test.iso
X86_64_GRUB_CFG := boot/grub-x86_64.cfg
X86_64_EXCEPTION_TEST_GRUB_CFG := boot/grub-x86_64-exception-test.cfg
X86_64_BOOT32_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/boot32.o
X86_64_START_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/start.o
X86_64_IDT_STUBS_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/idt_stubs.o
X86_64_USER_MODE_ASM_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/user_mode_asm.o
X86_64_USERLAND_IMAGES_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/userland_images.o
X86_64_HIGHER_HALF_PROBE_ASM_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/higher_half_probe_asm.o
X86_64_HIGHER_HALF_PROBE_C_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/higher_half_probe.o
X86_64_KERNEL_C_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/kernel.o
X86_64_CONSOLE_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/console.o
X86_64_BOOT_INFO_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/boot_info.o
X86_64_BOOT_CONTEXT_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/boot_context.o
X86_64_CPUID_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/cpuid.o
X86_64_ACPI_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/acpi.o
X86_64_AHCI_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/ahci.o
X86_64_NVME_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/nvme.o
X86_64_BLOCK_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/block.o
X86_64_GPT_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/gpt.o
X86_64_ROOT_VOLUME_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/root_volume.o
X86_64_STORAGE_GEOMETRY_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/storage_geometry.o
X86_64_PCI_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/pci.o
X86_64_STORAGE_HW_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/storage_hw.o
X86_64_DESKTOP_SERVICES_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/desktop_services.o
X86_64_DEVICE_SERVICES_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/device_services.o
X86_64_FB_TERMINAL_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/fb_terminal.o
X86_64_FRAMEBUFFER_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/framebuffer.o
X86_64_RUNTIME_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/runtime.o
X86_64_HEAP_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/heap.o
X86_64_LIAMFS_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/liamfs.o
X86_64_PROCESS_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/process.o
X86_64_USER_MODE_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/user_mode.o
X86_64_VFS_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/vfs.o
X86_64_GDT_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/gdt.o
X86_64_TSS_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/tss.o
X86_64_MEMORY_LAYOUT_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/memory_layout.o
X86_64_PAGING_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/paging.o
X86_64_PAGING_PLAN_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/paging_plan.o
X86_64_PAGING_BUILDER_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/paging_builder.o
X86_64_PMM_PLAN_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/pmm_plan.o
X86_64_PMM_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/pmm.o
X86_64_IDT_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/idt.o
X86_64_PS2_KEYBOARD_OBJ := $(X86_64_BUILD_DIR)/kernel/arch/x86_64/ps2_keyboard.o
X86_64_BOOT_OBJ := $(X86_64_BOOT32_OBJ) $(X86_64_START_OBJ) $(X86_64_IDT_STUBS_OBJ) $(X86_64_USER_MODE_ASM_OBJ) $(X86_64_USERLAND_IMAGES_OBJ) $(X86_64_HIGHER_HALF_PROBE_ASM_OBJ) $(X86_64_HIGHER_HALF_PROBE_C_OBJ) $(X86_64_KERNEL_C_OBJ) $(X86_64_CONSOLE_OBJ) $(X86_64_BOOT_INFO_OBJ) $(X86_64_BOOT_CONTEXT_OBJ) $(X86_64_CPUID_OBJ) $(X86_64_ACPI_OBJ) $(X86_64_AHCI_OBJ) $(X86_64_NVME_OBJ) $(X86_64_BLOCK_OBJ) $(X86_64_GPT_OBJ) $(X86_64_ROOT_VOLUME_OBJ) $(X86_64_STORAGE_GEOMETRY_OBJ) $(X86_64_PCI_OBJ) $(X86_64_STORAGE_HW_OBJ) $(X86_64_DESKTOP_SERVICES_OBJ) $(X86_64_DEVICE_SERVICES_OBJ) $(X86_64_FRAMEBUFFER_OBJ) $(X86_64_FB_TERMINAL_OBJ) $(X86_64_RUNTIME_OBJ) $(X86_64_HEAP_OBJ) $(X86_64_LIAMFS_OBJ) $(X86_64_PROCESS_OBJ) $(X86_64_USER_MODE_OBJ) $(X86_64_VFS_OBJ) $(X86_64_GDT_OBJ) $(X86_64_TSS_OBJ) $(X86_64_MEMORY_LAYOUT_OBJ) $(X86_64_PAGING_OBJ) $(X86_64_PAGING_PLAN_OBJ) $(X86_64_PAGING_BUILDER_OBJ) $(X86_64_PMM_PLAN_OBJ) $(X86_64_PMM_OBJ) $(X86_64_IDT_OBJ) $(X86_64_PS2_KEYBOARD_OBJ)

ARCH ?= i386
SUPPORTED_ARCHES := i386 x86_64
ARCH_DIR := kernel/arch/$(ARCH)

ASM := nasm
CC := clang
LD := ld.lld
GRUB_FILE := grub-file
QEMU := qemu-system-i386

ASMFLAGS_i386 := -f elf32
CFLAGS_i386 := -target i386-elf -ffreestanding -fno-stack-protector -fno-pic -fno-builtin -mno-sse -mno-mmx -Wall -Wextra -MMD -MP -O0
LDFLAGS_i386 := -T linker.ld -nostdlib -m elf_i386
QEMU_i386 := qemu-system-i386

ASMFLAGS_x86_64 := -f elf64
CFLAGS_x86_64 := -target x86_64-elf -ffreestanding -fno-stack-protector -fno-pic -fno-builtin -mno-red-zone -mno-sse -mno-sse2 -mno-mmx -Wall -Wextra -MMD -MP -O0
LDFLAGS_x86_64 := -T linker.x86_64.ld -nostdlib -m elf_x86_64
X86_64_USERLAND_LDFLAGS := -nostdlib -m elf_x86_64
QEMU_x86_64 := qemu-system-x86_64

ASMFLAGS := $(ASMFLAGS_$(ARCH))
BASE_CFLAGS := $(CFLAGS_$(ARCH))
CFLAGS := $(BASE_CFLAGS)
LDFLAGS := $(LDFLAGS_$(ARCH))
QEMU := $(QEMU_$(ARCH))

ifneq ($(filter $(ARCH),$(SUPPORTED_ARCHES)),$(ARCH))
$(error Unsupported ARCH '$(ARCH)'. Supported: $(SUPPORTED_ARCHES))
endif

ifeq ($(ARCH),x86_64)
$(error Use the explicit x86_64 targets: 'make x86_64-kernel', 'make x86_64-iso', or 'make x86_64-run'. The legacy ARCH variable is only for the i386 reference path.)
endif

ASM_SRC := \
	$(ARCH_DIR)/start.asm \
	$(ARCH_DIR)/gdt_load.asm \
	$(ARCH_DIR)/idt_stubs.asm \
	$(ARCH_DIR)/paging_load.asm \
	$(ARCH_DIR)/context_switch.asm \
	$(ARCH_DIR)/irq.asm \
	$(ARCH_DIR)/ring3_entry.asm \
	kernel/userland/userland_images.asm

C_SRC := \
	kernel/core/kernel.c \
	kernel/core/boot.c \
	kernel/core/kernel_symbols.c \
	kernel/core/log.c \
	kernel/core/panic.c \
	kernel/core/assert.c \
	kernel/core/status.c \
	kernel/core/string.c \
	kernel/core/system.c \
	kernel/core/shell.c \
	kernel/core/scheduler.c \
	kernel/core/process.c \
	kernel/core/fd_table.c \
	kernel/core/user_image.c \
	kernel/core/exec.c \
	kernel/core/syscall.c \
	kernel/fs/vfs.c \
	kernel/fs/initramfs.c \
	kernel/loader/flat_binary.c \
	kernel/loader/elf32.c \
	$(ARCH_DIR)/gdt.c \
	$(ARCH_DIR)/tss.c \
	$(ARCH_DIR)/ring3.c \
	$(ARCH_DIR)/idt.c \
	$(ARCH_DIR)/pic.c \
	$(ARCH_DIR)/paging.c \
	kernel/drivers/vga.c \
	kernel/drivers/timer.c \
	kernel/drivers/keyboard.c \
	kernel/memory/pmm.c \
	kernel/memory/heap.c \
	kernel/memory/vmm.c

ASM_OBJ := $(patsubst %.asm,$(BUILD_DIR)/%.o,$(ASM_SRC))
C_OBJ := $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SRC))
USERLAND_IMAGES_OBJ := $(BUILD_DIR)/kernel/userland/userland_images.o

USERLAND_FLAT_NAMES := \
	init \
	hello \
	about \
	pid \
	ticks \
	syscheck \
	sysbadptr \
	os-release \
	cat \
	clear \
	help \
	uptime \
	args \
	echo \
	sh

USERLAND_FLAT_SRC := \
	$(foreach name,$(USERLAND_FLAT_NAMES),userland/flat/$(name)/$(name).asm)

USERLAND_FLAT_BIN := \
	$(addprefix $(USERLAND_BUILD_DIR)/,$(addsuffix .bin,$(USERLAND_FLAT_NAMES)))

VPATH := \
	$(ARCH_DIR) \
	kernel/core \
	kernel/fs \
	kernel/loader \
	kernel/drivers \
	kernel/memory \
	kernel/userland

.PHONY: all clean run run-debug debug check-tools userland x86_64-info x86_64-check-tools x86_64-iso-check-tools x86_64-run-check-tools x86_64-kernel x86_64-iso x86_64-usb-image x86_64-run x86_64-run-gui x86_64-run-usb x86_64-smoke x86_64-exception-test-iso x86_64-exception-test-run

all: $(ISO)

debug: CFLAGS := $(BASE_CFLAGS) -DLIAM_OS_DEBUG
debug: clean $(ISO)

check-tools:
	@command -v $(ASM) >/dev/null || (echo "Missing tool: $(ASM)" && exit 1)
	@command -v $(CC) >/dev/null || (echo "Missing tool: $(CC)" && exit 1)
	@command -v $(LD) >/dev/null || (echo "Missing tool: $(LD)" && exit 1)
	@command -v grub-mkrescue >/dev/null || (echo "Missing tool: grub-mkrescue" && exit 1)
	@command -v $(QEMU) >/dev/null || (echo "Missing tool: $(QEMU)" && exit 1)

x86_64-check-tools:
	@command -v $(ASM) >/dev/null || (echo "Missing tool: $(ASM)" && exit 1)
	@command -v $(CC) >/dev/null || (echo "Missing tool: $(CC)" && exit 1)
	@command -v $(LD) >/dev/null || (echo "Missing tool: $(LD)" && exit 1)
	@command -v $(GRUB_FILE) >/dev/null || (echo "Missing tool: $(GRUB_FILE)" && exit 1)

x86_64-iso-check-tools: x86_64-check-tools
	@command -v grub-mkrescue >/dev/null || (echo "Missing tool: grub-mkrescue" && exit 1)

x86_64-run-check-tools: x86_64-iso-check-tools
	@command -v $(QEMU_x86_64) >/dev/null || (echo "Missing tool: $(QEMU_x86_64)" && exit 1)

x86_64-info:
	@echo "Liam_OS x86_64 path is the active target architecture."
	@echo "From the repository root, make, make run, and make check target x86_64."
	@echo "Inside core/, use explicit x86_64-* targets; bare make remains the legacy i386 reference path."
	@echo "Targets: make x86_64-kernel, make x86_64-iso, make x86_64-run"
	@echo "Artifacts: $(X86_64_KERNEL), $(X86_64_ISO), and $(X86_64_USB_IMAGE)"
	@echo "Optional self-test targets: make x86_64-exception-test-iso and make x86_64-exception-test-run"
	@echo "Interactive x86_64 serial I/O is routed to the terminal by make x86_64-run."

x86_64-kernel: x86_64-check-tools $(X86_64_KERNEL)
	@echo "Built x86_64 kernel artifact: $(X86_64_KERNEL)"

x86_64-iso: x86_64-iso-check-tools $(X86_64_ISO)
	@echo "Built x86_64 ISO: $(X86_64_ISO)"

x86_64-usb-image: x86_64-iso-check-tools $(X86_64_USB_IMAGE)
	@echo "Built x86_64 USB image: $(X86_64_USB_IMAGE)"

x86_64-run: x86_64-run-check-tools $(X86_64_ISO)
	$(QEMU_x86_64) -display none -monitor none -serial stdio -boot d -cdrom $(X86_64_ISO)

x86_64-run-gui: x86_64-run-check-tools $(X86_64_ISO)
	$(QEMU_x86_64) -serial stdio -boot d -cdrom $(X86_64_ISO)

x86_64-run-usb: x86_64-run-check-tools $(X86_64_USB_IMAGE)
	../scripts/check-x86_64-usb.sh "$(abspath $(X86_64_USB_IMAGE))" --interactive

x86_64-smoke:
	../scripts/check-x86_64.sh

x86_64-exception-test-iso: x86_64-iso-check-tools $(X86_64_EXCEPTION_TEST_ISO)
	@echo "Built x86_64 exception self-test ISO: $(X86_64_EXCEPTION_TEST_ISO)"

x86_64-exception-test-run: x86_64-run-check-tools $(X86_64_EXCEPTION_TEST_ISO)
	$(QEMU_x86_64) -display none -monitor none -serial stdio -boot d -cdrom $(X86_64_EXCEPTION_TEST_ISO)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(X86_64_BUILD_DIR): | $(BUILD_DIR)
	mkdir -p $(X86_64_BUILD_DIR)

$(X86_64_USERLAND_BUILD_DIR): | $(X86_64_BUILD_DIR)
	mkdir -p $(X86_64_USERLAND_BUILD_DIR)

$(USERLAND_BUILD_DIR): | $(BUILD_DIR)
	mkdir -p $(USERLAND_BUILD_DIR)

userland: $(USERLAND_FLAT_BIN)

define BUILD_USERLAND_FLAT
$(USERLAND_BUILD_DIR)/$(1).bin: userland/flat/$(1)/$(1).asm | $(USERLAND_BUILD_DIR)
	$$(ASM) -f bin $$< -o $$@
endef

$(foreach name,$(USERLAND_FLAT_NAMES),$(eval $(call BUILD_USERLAND_FLAT,$(name))))

$(USERLAND_IMAGES_OBJ): $(USERLAND_FLAT_BIN)

$(X86_64_USERLAND_INIT_OBJ): userland/x86_64/init/init.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_INIT_ELF): $(X86_64_USERLAND_INIT_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_INIT_OBJ) -o $@

$(X86_64_USERLAND_AUDIOD_OBJ): userland/x86_64/audiod/audiod.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_AUDIOD_ELF): $(X86_64_USERLAND_AUDIOD_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_AUDIOD_OBJ) -o $@

$(X86_64_USERLAND_DATATEST_OBJ): userland/x86_64/datatest/datatest.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_DATATEST_ELF): $(X86_64_USERLAND_DATATEST_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_DATATEST_OBJ) -o $@

$(X86_64_USERLAND_DEVICE_MANAGER_OBJ): userland/x86_64/device-manager/device-manager.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_DEVICE_MANAGER_ELF): $(X86_64_USERLAND_DEVICE_MANAGER_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_DEVICE_MANAGER_OBJ) -o $@

$(X86_64_USERLAND_EVENTD_OBJ): userland/x86_64/eventd/eventd.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_EVENTD_ELF): $(X86_64_USERLAND_EVENTD_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_EVENTD_OBJ) -o $@

$(X86_64_USERLAND_FILE_MANAGER_OBJ): userland/x86_64/file-manager/file-manager.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_FILE_MANAGER_ELF): $(X86_64_USERLAND_FILE_MANAGER_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_FILE_MANAGER_OBJ) -o $@

$(X86_64_USERLAND_HELLO_OBJ): userland/x86_64/hello/hello.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_HELLO_ELF): $(X86_64_USERLAND_HELLO_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_HELLO_OBJ) -o $@

$(X86_64_USERLAND_INPUTD_OBJ): userland/x86_64/inputd/inputd.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_INPUTD_ELF): $(X86_64_USERLAND_INPUTD_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_INPUTD_OBJ) -o $@

$(X86_64_USERLAND_SESSIOND_OBJ): userland/x86_64/sessiond/sessiond.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_SESSIOND_ELF): $(X86_64_USERLAND_SESSIOND_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_SESSIOND_OBJ) -o $@

$(X86_64_USERLAND_SETTINGS_OBJ): userland/x86_64/settings/settings.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_SETTINGS_ELF): $(X86_64_USERLAND_SETTINGS_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_SETTINGS_OBJ) -o $@

$(X86_64_USERLAND_STORAGED_OBJ): userland/x86_64/storaged/storaged.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_STORAGED_ELF): $(X86_64_USERLAND_STORAGED_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_STORAGED_OBJ) -o $@

$(X86_64_USERLAND_SYSINFO_OBJ): userland/x86_64/sysinfo/sysinfo.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_SYSINFO_ELF): $(X86_64_USERLAND_SYSINFO_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_SYSINFO_OBJ) -o $@

$(X86_64_USERLAND_SYSTEM_MONITOR_OBJ): userland/x86_64/system-monitor/system-monitor.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_SYSTEM_MONITOR_ELF): $(X86_64_USERLAND_SYSTEM_MONITOR_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_SYSTEM_MONITOR_OBJ) -o $@

$(X86_64_USERLAND_TERMINAL_OBJ): userland/x86_64/terminal/terminal.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_TERMINAL_ELF): $(X86_64_USERLAND_TERMINAL_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_TERMINAL_OBJ) -o $@

$(X86_64_USERLAND_TEXT_EDITOR_OBJ): userland/x86_64/text-editor/text-editor.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_TEXT_EDITOR_ELF): $(X86_64_USERLAND_TEXT_EDITOR_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_TEXT_EDITOR_OBJ) -o $@

$(X86_64_USERLAND_TIMED_OBJ): userland/x86_64/timed/timed.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_TIMED_ELF): $(X86_64_USERLAND_TIMED_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_TIMED_OBJ) -o $@

$(X86_64_USERLAND_WINDOWD_OBJ): userland/x86_64/windowd/windowd.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_WINDOWD_ELF): $(X86_64_USERLAND_WINDOWD_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_WINDOWD_OBJ) -o $@

$(X86_64_USERLAND_WINDOWD_SERVICE_OBJ): userland/x86_64/windowd-service/windowd-service.asm | $(X86_64_USERLAND_BUILD_DIR)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_WINDOWD_SERVICE_ELF): $(X86_64_USERLAND_WINDOWD_SERVICE_OBJ) $(X86_64_USERLAND_LINKER) | $(X86_64_USERLAND_BUILD_DIR)
	$(LD) $(X86_64_USERLAND_LDFLAGS) -T $(X86_64_USERLAND_LINKER) $(X86_64_USERLAND_WINDOWD_SERVICE_OBJ) -o $@

$(X86_64_BOOT32_OBJ): kernel/arch/x86_64/boot32.asm | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_START_OBJ): kernel/arch/x86_64/start.asm | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_IDT_STUBS_OBJ): kernel/arch/x86_64/idt_stubs.asm | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USER_MODE_ASM_OBJ): kernel/arch/x86_64/user_mode.asm | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_USERLAND_IMAGES_OBJ): kernel/arch/x86_64/userland_images.asm $(X86_64_USERLAND_INIT_ELF) $(X86_64_USERLAND_AUDIOD_ELF) $(X86_64_USERLAND_DATATEST_ELF) $(X86_64_USERLAND_DEVICE_MANAGER_ELF) $(X86_64_USERLAND_EVENTD_ELF) $(X86_64_USERLAND_HELLO_ELF) $(X86_64_USERLAND_INPUTD_ELF) $(X86_64_USERLAND_SESSIOND_ELF) $(X86_64_USERLAND_STORAGED_ELF) $(X86_64_USERLAND_SYSINFO_ELF) $(X86_64_USERLAND_TIMED_ELF) $(X86_64_USERLAND_WINDOWD_ELF) $(X86_64_USERLAND_WINDOWD_SERVICE_ELF) $(X86_64_USERLAND_FILE_MANAGER_ELF) $(X86_64_USERLAND_SETTINGS_ELF) $(X86_64_USERLAND_SYSTEM_MONITOR_ELF) $(X86_64_USERLAND_TERMINAL_ELF) $(X86_64_USERLAND_TEXT_EDITOR_ELF) | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_HIGHER_HALF_PROBE_ASM_OBJ): kernel/arch/x86_64/higher_half_probe.asm | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS_x86_64) $< -o $@

$(X86_64_HIGHER_HALF_PROBE_C_OBJ): kernel/arch/x86_64/higher_half_probe.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_KERNEL_C_OBJ): kernel/arch/x86_64/kernel.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_CONSOLE_OBJ): kernel/arch/x86_64/console.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_BOOT_INFO_OBJ): kernel/arch/x86_64/boot_info.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_BOOT_CONTEXT_OBJ): kernel/arch/x86_64/boot_context.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_CPUID_OBJ): kernel/arch/x86_64/cpuid.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_ACPI_OBJ): kernel/arch/x86_64/acpi.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_AHCI_OBJ): kernel/arch/x86_64/ahci.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_NVME_OBJ): kernel/arch/x86_64/nvme.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_BLOCK_OBJ): kernel/arch/x86_64/block.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_GPT_OBJ): kernel/arch/x86_64/gpt.c kernel/arch/x86_64/gpt.h | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_ROOT_VOLUME_OBJ): kernel/arch/x86_64/root_volume.c kernel/arch/x86_64/root_volume.h | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_STORAGE_GEOMETRY_OBJ): kernel/arch/x86_64/storage_geometry.c kernel/arch/x86_64/storage_geometry.h | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PCI_OBJ): kernel/arch/x86_64/pci.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_STORAGE_HW_OBJ): kernel/arch/x86_64/storage_hw.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_DESKTOP_SERVICES_OBJ): kernel/arch/x86_64/desktop_services.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_DEVICE_SERVICES_OBJ): kernel/arch/x86_64/device_services.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_FB_TERMINAL_OBJ): kernel/arch/x86_64/fb_terminal.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_FRAMEBUFFER_OBJ): kernel/arch/x86_64/framebuffer.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_RUNTIME_OBJ): kernel/arch/x86_64/runtime.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_HEAP_OBJ): kernel/arch/x86_64/heap.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_LIAMFS_OBJ): kernel/arch/x86_64/liamfs.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PROCESS_OBJ): kernel/arch/x86_64/process.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_USER_MODE_OBJ): kernel/arch/x86_64/user_mode.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_VFS_OBJ): kernel/arch/x86_64/vfs.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_GDT_OBJ): kernel/arch/x86_64/gdt.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_TSS_OBJ): kernel/arch/x86_64/tss.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_MEMORY_LAYOUT_OBJ): kernel/arch/x86_64/memory_layout.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PAGING_OBJ): kernel/arch/x86_64/paging.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PAGING_PLAN_OBJ): kernel/arch/x86_64/paging_plan.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PAGING_BUILDER_OBJ): kernel/arch/x86_64/paging_builder.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PMM_PLAN_OBJ): kernel/arch/x86_64/pmm_plan.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PMM_OBJ): kernel/arch/x86_64/pmm.c | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_IDT_OBJ): kernel/arch/x86_64/idt.c kernel/arch/x86_64/ps2_keyboard.h | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_PS2_KEYBOARD_OBJ): kernel/arch/x86_64/ps2_keyboard.c kernel/arch/x86_64/ps2_keyboard.h | $(X86_64_BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS_x86_64) -c $< -o $@

$(X86_64_KERNEL): $(X86_64_BOOT_OBJ) linker.x86_64.ld | $(X86_64_BUILD_DIR)
	$(LD) $(LDFLAGS_x86_64) $(X86_64_BOOT_OBJ) -o $@
	$(GRUB_FILE) --is-x86-multiboot2 $@

$(X86_64_ISO): $(X86_64_KERNEL) $(X86_64_GRUB_CFG)
	rm -rf $(X86_64_ISO_DIR)
	mkdir -p $(X86_64_ISO_DIR)/boot/grub
	cp $(X86_64_KERNEL) $(X86_64_ISO_DIR)/boot/kernel.elf
	cp $(X86_64_GRUB_CFG) $(X86_64_ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $(X86_64_ISO) $(X86_64_ISO_DIR)

$(X86_64_USB_IMAGE): $(X86_64_ISO) ../scripts/install-x86_64-to-disk-image.sh
	../scripts/install-x86_64-to-disk-image.sh --yes "$(abspath $(X86_64_USB_IMAGE))"

$(X86_64_EXCEPTION_TEST_ISO): $(X86_64_KERNEL) $(X86_64_EXCEPTION_TEST_GRUB_CFG)
	rm -rf $(X86_64_EXCEPTION_TEST_ISO_DIR)
	mkdir -p $(X86_64_EXCEPTION_TEST_ISO_DIR)/boot/grub
	cp $(X86_64_KERNEL) $(X86_64_EXCEPTION_TEST_ISO_DIR)/boot/kernel.elf
	cp $(X86_64_EXCEPTION_TEST_GRUB_CFG) $(X86_64_EXCEPTION_TEST_ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $(X86_64_EXCEPTION_TEST_ISO) $(X86_64_EXCEPTION_TEST_ISO_DIR)

$(BUILD_DIR)/%.o: %.asm | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL): $(ASM_OBJ) $(C_OBJ) linker.ld
	$(LD) $(LDFLAGS) $(ASM_OBJ) $(C_OBJ) -o $@
	$(GRUB_FILE) --is-x86-multiboot $@

$(ISO): $(KERNEL) boot/grub.cfg
	rm -rf $(ISO_DIR)
	mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/kernel.bin
	cp boot/grub.cfg $(ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $(ISO) $(ISO_DIR)

clean:
	rm -rf $(BUILD_DIR)

run: check-tools $(ISO)
	$(QEMU) -cdrom $(ISO)

run-debug: debug
	$(QEMU) -cdrom $(ISO)

# Rebuild C objects when shared headers (including ABI structs) change.
-include $(C_OBJ:.o=.d) $(X86_64_BOOT_OBJ:.o=.d)
