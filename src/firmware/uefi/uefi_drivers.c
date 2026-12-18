/* =========================================================================
 * uefi_drivers.c - The driver layer on UEFI. Implements every drv_* function
 * declared in src/baremetal/drivers/ by calling UEFI services. This is the
 * only file that talks to UEFI for hardware access. A bare-metal build
 * provides the same drv_* names in src/baremetal/drivers/ instead, and this
 * file is not compiled.
 * ========================================================================= */

#include "uefi.h"
#include "drivers/display/display.h"
#include "drivers/input/input.h"
#include "drivers/system/system.h"
#include "drivers/audio/audio.h"
#include "drivers/fs/fs.h"
#include "drivers/input/usb_xhci.h"
#include "drivers/input/usb_ehci.h"
#include "drivers/input/keyboard_layout.h"

static EFI_SYSTEM_TABLE  *g_st = NULL;
static EFI_BOOT_SERVICES *g_bs = NULL;

/* Called once from efi_main() before anything else */
void platform_uefi_init(EFI_SYSTEM_TABLE *st) {
    g_st = st;
    g_bs = st->BootServices;

    /* The firmware arms a ~5 minute watchdog and resets the machine when the
     * application neither exits nor calls ExitBootServices. Disable it. */
    g_bs->SetWatchdogTimer(0, 0, 0, NULL);
}

/* ------------------------------------------------------------------ display */

int drv_display_init(DrvDisplayMode *mode) {
    EFI_GUID gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    EFI_STATUS status;

    if (!mode) return 0;

    status = g_bs->LocateProtocol(&gop_guid, NULL, (void **)&gop);
    if (EFI_ERROR(status) || !gop) return 0;

    mode->framebuffer = (uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase;
    mode->width = gop->Mode->Info->HorizontalResolution;
    mode->height = gop->Mode->Info->VerticalResolution;
    mode->pitch = gop->Mode->Info->PixelsPerScanLine;
    mode->swap_rb = (gop->Mode->Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor);
    return 1;
}

/* ------------------------------------------------------------------ keyboard */

int drv_keyboard_present(void) {
    return g_st != NULL && g_st->ConIn != NULL;
}

int drv_keyboard_read(char *out) {
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *conin;
    EFI_INPUT_KEY key;

    if (!out || !g_st) return 0;
    conin = g_st->ConIn;
    if (!conin) return 0;

    for (;;) {
        EFI_STATUS status = conin->ReadKeyStroke(conin, &key);
        if (EFI_ERROR(status)) return 0;      /* EFI_NOT_READY: nothing pending */

        if (key.UnicodeChar >= 32 && key.UnicodeChar <= 126) {
            /* The firmware reports US-layout characters: convert to AZERTY */
            char mapped = keyboard_layout_map((char)key.UnicodeChar);
            if (mapped == 0) continue;   /* key with no displayable AZERTY character */
            *out = mapped;
            return 1;
        }
        if (key.UnicodeChar == 0x0D) {
            *out = '\r';
            return 1;
        }
        if (key.UnicodeChar == 0x08) {
            *out = '\b';
            return 1;
        }
        /* Other keys (arrows, F-keys) are skipped for now */
    }
}

/* ------------------------------------------------------------------ system */

static int guid_equal(const EFI_GUID *a, const EFI_GUID *b) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    uint32_t i;
    for (i = 0; i < sizeof(EFI_GUID); i++) {
        if (pa[i] != pb[i]) return 0;
    }
    return 1;
}

int drv_system_firmware_info(DrvFirmwareInfo *info) {
    EFI_GUID acpi2 = EFI_ACPI_20_TABLE_GUID;
    EFI_GUID acpi1 = ACPI_TABLE_GUID;
    const CHAR16 *vendor;
    uint32_t i;
    UINTN t;

    if (!info) return 0;

    info->firmware_rev = g_st->FirmwareRevision;

    info->firmware_vendor[0] = '\0';
    vendor = g_st->FirmwareVendor;
    if (vendor) {
        for (i = 0; i < sizeof(info->firmware_vendor) - 1U && vendor[i] != 0; i++) {
            info->firmware_vendor[i] = (vendor[i] >= 32 && vendor[i] <= 126) ? (char)vendor[i] : '?';
        }
        info->firmware_vendor[i] = '\0';
    }

    /* ACPI 2.0 RSDP preferred, ACPI 1.0 accepted as fallback */
    info->acpi_rsdp = 0;
    for (t = 0; t < g_st->NumberOfTableEntries; t++) {
        EFI_CONFIGURATION_TABLE *ct = &g_st->ConfigurationTable[t];
        if (guid_equal(&ct->VendorGuid, &acpi2)) {
            info->acpi_rsdp = (uint64_t)(uintptr_t)ct->VendorTable;
            break;
        }
        if (info->acpi_rsdp == 0 && guid_equal(&ct->VendorGuid, &acpi1)) {
            info->acpi_rsdp = (uint64_t)(uintptr_t)ct->VendorTable;
        }
    }
    return 1;
}

void *drv_system_alloc_pages(uint64_t bytes) {
    EFI_PHYSICAL_ADDRESS phys;
    EFI_STATUS status = g_bs->AllocatePages(AllocateAnyPages, EfiLoaderData,
                                            EFI_PAGES(bytes), &phys);
    if (EFI_ERROR(status)) return NULL;
    return (void *)(uintptr_t)phys;
}

void drv_system_stall_us(uint32_t us) {
    g_bs->Stall(us);
}

/* The TSC is calibrated once against the firmware's Stall() (50 ms), then
 * used as a clock. Needs a constant-rate TSC (all CPUs since Nehalem). */
#define TSC_CALIBRATION_US 50000U

static uint64_t g_tsc_per_us = 0;
static uint64_t g_tsc_base = 0;

static void tsc_calibrate(void) {
    uint64_t t0 = rdtsc();
    g_bs->Stall(TSC_CALIBRATION_US);
    uint64_t t1 = rdtsc();

    g_tsc_per_us = (t1 - t0) / TSC_CALIBRATION_US;
    if (g_tsc_per_us == 0) g_tsc_per_us = 1;
    g_tsc_base = t1;
}

uint64_t drv_system_time_us(void) {
    if (g_tsc_per_us == 0) tsc_calibrate();
    return (rdtsc() - g_tsc_base) / g_tsc_per_us;
}

void drv_system_reset(void) {
    g_st->RuntimeServices->ResetSystem(EfiResetCold, 0, 0, NULL);
}

void drv_system_poweroff(void) {
    g_st->RuntimeServices->ResetSystem(EfiResetShutdown, 0, 0, NULL);
}

/* ------------------------------------------------------------------ PCI */

/* Looks for a PCI function of the given class, subclass and programming
 * interface (prog < 0 matches any). Uses the PCI I/O protocol to read the
 * class code (config offset 0x08: revision, prog IF, subclass, class). */
static int pci_class_present(uint8_t cls, uint8_t sub, int prog) {
    EFI_GUID pci_guid = EFI_PCI_IO_PROTOCOL_GUID;
    EFI_HANDLE *handles = NULL;
    UINTN count = 0;
    UINTN i;
    int found = 0;

    if (!g_bs) return 0;
    if (EFI_ERROR(g_bs->LocateHandleBuffer(EFI_LOCATE_BY_PROTOCOL, &pci_guid, NULL, &count, &handles))) {
        return 0;
    }

    for (i = 0; i < count && !found; i++) {
        EFI_PCI_IO_PROTOCOL *pci = NULL;
        uint32_t reg = 0;
        uint8_t dev_prog;
        uint8_t dev_sub;
        uint8_t dev_cls;

        if (EFI_ERROR(g_bs->HandleProtocol(handles[i], &pci_guid, (void **)&pci))) continue;
        if (EFI_ERROR(pci->Pci.Read(pci, EfiPciIoWidthUint32, 0x08U, 1, &reg))) continue;

        dev_prog = (uint8_t)(reg >> 8);
        dev_sub = (uint8_t)(reg >> 16);
        dev_cls = (uint8_t)(reg >> 24);
        if (dev_cls == cls && dev_sub == sub && (prog < 0 || dev_prog == (uint8_t)prog)) {
            found = 1;
        }
    }

    if (handles) g_bs->FreePool(handles);
    return found;
}

int drv_usb_xhci_present(void) {
    return pci_class_present(0x0C, 0x03, 0x30);   /* Serial bus / USB / xHCI */
}

int drv_usb_ehci_present(void) {
    return pci_class_present(0x0C, 0x03, 0x20);   /* Serial bus / USB / EHCI */
}

int drv_audio_hda_present(void) {
    return pci_class_present(0x04, 0x03, -1);     /* Multimedia / audio controller */
}

/* ------------------------------------------------------------------ audio / fs */

/* No UEFI equivalent is used for these: the drivers report "not available" */
int drv_audio_init(void) {
    return 0;
}

int drv_fs_mount(void) {
    return 0;
}