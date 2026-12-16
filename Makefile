# =========================================================================
# Makefile - Usage: make [PLATFORM=uefi | baremetal]
#   uefi      : services UEFI actifs (src/firmware/uefi/)
#   baremetal : no firmware, own drivers (src/baremetal/)
# =========================================================================

CC      = gcc
OBJCOPY = objcopy
PLATFORM ?= uefi

ifeq ($(PLATFORM),uefi)
PLATFORM_SRCS = $(wildcard src/firmware/uefi/*.c) src/baremetal/drivers/input/keyboard_layout.c
else ifeq ($(PLATFORM),baremetal)
PLATFORM_SRCS = $(wildcard src/baremetal/*.c) $(wildcard src/baremetal/drivers/*/*.c)
else
$(error Unknown PLATFORM '$(PLATFORM)': use uefi or baremetal)
endif

# Target: UEFI 2.3.1+ baseline, Sandy Bridge / Ivy Bridge safe.
# x86-64-v2 = SSE4.2 + POPCNT only (no AVX, AES-NI or PCLMUL, which some
# Pentium/Celeron parts lack); -mtune keeps the scheduling tuned for Sandy Bridge.
CFLAGS = -ffreestanding -fno-stack-protector -fno-stack-check -fno-builtin \
         -fshort-wchar -mno-red-zone -fpie -fcf-protection=none \
         -march=x86-64-v2 -mtune=sandybridge -mno-avx -mno-avx2 -mno-fma -mno-f16c -mno-rdrnd \
           -MMD -MP \
         -Wall -Wextra -O2 \
         -Isrc/api -Isrc/boot -Isrc/firmware/uefi -Isrc/baremetal -Isrc/shell

LDFLAGS = -nostdlib -no-pie -Wl,-T,src/boot/efi.lds

SRCS = src/boot/efi_header.S \
       src/boot/efi_main.c \
       src/boot/libc_min.c \
       src/boot/memtype.c \
       src/shell/shell_main.c \
       src/shell/console.c \
       src/shell/commands.c \
       src/shell/font8x8.c \
       $(PLATFORM_SRCS)

OBJS = $(patsubst src/%.c, build/obj/%.o, $(patsubst src/%.S, build/obj/%.o, $(SRCS)))
ELF  = build/BOOTX64.elf
EFI  = build/esp/EFI/BOOT/BOOTX64.EFI

all: $(EFI)

build/obj/%.o: src/%.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) src/boot/efi.lds
	@mkdir -p $(dir $@)
	@# Guard: the PE relocation table is empty, so no absolute address may be
	@# stored in the image (tables of pointers, function pointers in data...).
	@# Such a pointer would be wrong as soon as the firmware loads the image at
	@# another address than the linked one.
	@if readelf -rW $(filter-out build/obj/boot/efi_header.o,$(OBJS)) | grep -E 'R_X86_64_(64|32|32S) '; then \
		echo "ERROR: absolute relocation found (see above): pointers in static data are not allowed"; exit 1; fi
	$(CC) $(LDFLAGS) $(OBJS) -o $@

# Flat PE32+ image, as expected by the UEFI loader
$(EFI): $(ELF)
	@mkdir -p $(dir $@)
	$(OBJCOPY) -O binary $< $@

-include $(OBJS:.o=.d)

run: all
	qemu-system-x86_64 -bios build/OVMF.fd -drive format=raw,file=fat:rw:build/esp \
	-cpu SandyBridge,-avx,-f16c,-rdrand -m 2G -device qemu-xhci -device usb-kbd

clean:
	rm -rf build