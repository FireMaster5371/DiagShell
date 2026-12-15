/* =========================================================================
 * efi_main.c - UEFI entry point. Hands the system table to the platform
 * layer, then starts the application. Nothing else lives here.
 * ========================================================================= */

#include "uefi.h"

void platform_uefi_init(EFI_SYSTEM_TABLE *st);
void app_main(void);

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *system_table) {
    (void)image_handle;
    platform_uefi_init(system_table);
    app_main();
    return EFI_SUCCESS;
}
