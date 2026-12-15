#ifndef UEFI_H
#define UEFI_H

/* =========================================================================
 * uefi.h - Minimal UEFI 2.3.1 definitions, zero external dependencies.
 * We do not include gnu-efi's efi.h or efilib.h: everything is redefined
 * here so we keep full control over what we use.
 * ========================================================================= */

/* --- Base types -------------------------------------------------------- */
typedef unsigned char      UINT8;
typedef unsigned short     UINT16;
typedef unsigned int       UINT32;
typedef unsigned long long UINT64;
typedef signed char        INT8;
typedef signed short       INT16;
typedef signed int         INT32;
typedef signed long long   INT64;
typedef UINT64             UINTN;
typedef INT64              INTN;
typedef UINT16             CHAR16;
typedef unsigned char      BOOLEAN;
typedef void               VOID;

#define TRUE  1
#define FALSE 0
#define NULL  ((void *)0)

/* --- UEFI status codes ------------------------------------------------- */
typedef UINTN EFI_STATUS;
#define EFI_SUCCESS              0ULL
#define EFI_ERROR_BIT            (1ULL << 63)
#define EFI_ERROR(s)             ((s) & EFI_ERROR_BIT)
#define EFI_LOAD_ERROR           (EFI_ERROR_BIT | 1ULL)
#define EFI_INVALID_PARAMETER    (EFI_ERROR_BIT | 2ULL)
#define EFI_UNSUPPORTED          (EFI_ERROR_BIT | 3ULL)
#define EFI_NOT_FOUND            (EFI_ERROR_BIT | 14ULL)
#define EFI_OUT_OF_RESOURCES     (EFI_ERROR_BIT | 9ULL)

/* --- Handles and GUIDs ------------------------------------------------- */
typedef void *EFI_HANDLE;
typedef void *EFI_EVENT;

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

/* --- UEFI calling convention (Microsoft ABI on x86-64) ---------------- */
#define EFIAPI __attribute__((ms_abi))

/* --- Forward declarations ---------------------------------------------- */
struct _EFI_SYSTEM_TABLE;
struct _EFI_BOOT_SERVICES;
struct _EFI_RUNTIME_SERVICES;

/* --- Simple Text Output Protocol -------------------------------------- */
typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    void      *Reset;
    EFI_STATUS (EFIAPI *OutputString)(
        struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This,
        CHAR16 *String);
    void      *TestString;
    void      *QueryMode;
    void      *SetMode;
    EFI_STATUS (EFIAPI *SetAttribute)(
        struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This,
        UINTN Attribute);
    EFI_STATUS (EFIAPI *ClearScreen)(
        struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This);
    void      *SetCursorPosition;
    void      *EnableCursor;
    void      *Mode;
} EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

/* Text attributes */
#define EFI_BLACK             0x00
#define EFI_BLUE              0x01
#define EFI_GREEN             0x02
#define EFI_CYAN              0x03
#define EFI_RED               0x04
#define EFI_MAGENTA           0x05
#define EFI_BROWN             0x06
#define EFI_LIGHTGRAY         0x07
#define EFI_DARKGRAY          0x08
#define EFI_LIGHTBLUE         0x09
#define EFI_LIGHTGREEN        0x0A
#define EFI_LIGHTCYAN         0x0B
#define EFI_LIGHTRED          0x0C
#define EFI_LIGHTMAGENTA      0x0D
#define EFI_YELLOW            0x0E
#define EFI_WHITE             0x0F
#define EFI_BACKGROUND_BLACK      0x00
#define EFI_BACKGROUND_BLUE       0x10
#define EFI_BACKGROUND_GREEN      0x20
#define EFI_BACKGROUND_CYAN       0x30
#define EFI_BACKGROUND_RED        0x40
#define EFI_BACKGROUND_MAGENTA    0x50
#define EFI_BACKGROUND_BROWN      0x60
#define EFI_BACKGROUND_LIGHTGRAY  0x70
#define EFI_TEXT_ATTR(fg, bg) ((fg) | (bg))

/* --- Simple Text Input Protocol --------------------------------------- */
typedef struct {
    UINT16 ScanCode;
    CHAR16 UnicodeChar;
} EFI_INPUT_KEY;

#define SCAN_NULL      0x0000
#define SCAN_UP        0x0001
#define SCAN_DOWN      0x0002
#define SCAN_RIGHT     0x0003
#define SCAN_LEFT      0x0004
#define SCAN_HOME      0x0005
#define SCAN_END       0x0006
#define SCAN_INSERT    0x0007
#define SCAN_DELETE    0x0008
#define SCAN_PAGE_UP   0x0009
#define SCAN_PAGE_DOWN 0x000A
#define SCAN_F1        0x000B
#define SCAN_F2        0x000C
#define SCAN_F3        0x000D
#define SCAN_F4        0x000E
#define SCAN_F5        0x000F
#define SCAN_F6        0x0010
#define SCAN_F7        0x0011
#define SCAN_F8        0x0012
#define SCAN_F9        0x0013
#define SCAN_F10       0x0014
#define SCAN_ESC       0x0017

typedef struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL {
    void      *Reset;
    EFI_STATUS (EFIAPI *ReadKeyStroke)(
        struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This,
        EFI_INPUT_KEY *Key);
    EFI_EVENT  WaitForKey;
} EFI_SIMPLE_TEXT_INPUT_PROTOCOL;

/* --- GOP (Graphics Output Protocol) ----------------------------------- */
typedef enum {
    PixelRedGreenBlueReserved8BitPerColor,
    PixelBlueGreenRedReserved8BitPerColor,
    PixelBitMask,
    PixelBltOnly,
    PixelFormatMax
} EFI_GRAPHICS_PIXEL_FORMAT;

typedef struct {
    UINT32 RedMask;
    UINT32 GreenMask;
    UINT32 BlueMask;
    UINT32 ReservedMask;
} EFI_PIXEL_BITMASK;

typedef struct {
    UINT32                    Version;
    UINT32                    HorizontalResolution;
    UINT32                    VerticalResolution;
    EFI_GRAPHICS_PIXEL_FORMAT PixelFormat;
    EFI_PIXEL_BITMASK         PixelInformation;
    UINT32                    PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;

typedef struct {
    UINT32                              MaxMode;
    UINT32                              Mode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINTN                               SizeOfInfo;
    UINT64                              FrameBufferBase;
    UINTN                               FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

typedef struct _EFI_GRAPHICS_OUTPUT_PROTOCOL {
    void      *QueryMode;
    EFI_STATUS (EFIAPI *SetMode)(
        struct _EFI_GRAPHICS_OUTPUT_PROTOCOL *This,
        UINT32 ModeNumber);
    void      *Blt;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *Mode;
} EFI_GRAPHICS_OUTPUT_PROTOCOL;

#define EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID \
    { 0x9042a9de, 0x23dc, 0x4a38, { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } }

/* --- Memory map -------------------------------------------------------- */
typedef UINT32 EFI_MEMORY_TYPE;
#define EfiReservedMemoryType       0
#define EfiLoaderCode               1
#define EfiLoaderData               2
#define EfiBootServicesCode         3
#define EfiBootServicesData         4
#define EfiRuntimeServicesCode      5
#define EfiRuntimeServicesData      6
#define EfiConventionalMemory       7
#define EfiUnusableMemory           8
#define EfiACPIReclaimMemory        9
#define EfiACPIMemoryNVS            10
#define EfiMemoryMappedIO           11
#define EfiMemoryMappedIOPortSpace  12
#define EfiPalCode                  13
#define EfiMaxMemoryType            14

typedef UINT64 EFI_PHYSICAL_ADDRESS;
typedef UINT64 EFI_VIRTUAL_ADDRESS;

typedef struct {
    UINT32               Type;
    EFI_PHYSICAL_ADDRESS PhysicalStart;
    EFI_VIRTUAL_ADDRESS  VirtualStart;
    UINT64               NumberOfPages;
    UINT64               Attribute;
} EFI_MEMORY_DESCRIPTOR;

#define EFI_MEMORY_UC      0x0000000000000001ULL
#define EFI_MEMORY_WC      0x0000000000000002ULL
#define EFI_MEMORY_WT      0x0000000000000004ULL
#define EFI_MEMORY_WB      0x0000000000000008ULL
#define EFI_MEMORY_WP      0x0000000000001000ULL
#define EFI_MEMORY_RUNTIME 0x8000000000000000ULL

typedef enum {
    AllocateAnyPages,
    AllocateMaxAddress,
    AllocateAddress,
    MaxAllocateType
} EFI_ALLOCATE_TYPE;

/* --- Boot Services ---------------------------------------------------- */
typedef struct _EFI_BOOT_SERVICES {
    UINT8  Pad0[24];   /* EFI_TABLE_HEADER */

    /* Task priority */
    void  *RaiseTPL;
    void  *RestoreTPL;

    /* Memory allocation */
    EFI_STATUS (EFIAPI *AllocatePages)(
        EFI_ALLOCATE_TYPE    Type,
        EFI_MEMORY_TYPE      MemoryType,
        UINTN                Pages,
        EFI_PHYSICAL_ADDRESS *Memory);
    EFI_STATUS (EFIAPI *FreePages)(
        EFI_PHYSICAL_ADDRESS Memory,
        UINTN                Pages);
    EFI_STATUS (EFIAPI *GetMemoryMap)(
        UINTN                 *MemoryMapSize,
        EFI_MEMORY_DESCRIPTOR *MemoryMap,
        UINTN                 *MapKey,
        UINTN                 *DescriptorSize,
        UINT32                *DescriptorVersion);
    EFI_STATUS (EFIAPI *AllocatePool)(
        EFI_MEMORY_TYPE  PoolType,
        UINTN            Size,
        void           **Buffer);
    EFI_STATUS (EFIAPI *FreePool)(void *Buffer);

    /* Events */
    void  *CreateEvent;
    void  *SetTimer;
    EFI_STATUS (EFIAPI *WaitForEvent)(
        UINTN      NumberOfEvents,
        EFI_EVENT *Event,
        UINTN     *Index);
    void  *SignalEvent;
    void  *CloseEvent;
    void  *CheckEvent;

    /* Protocol handlers */
    void  *InstallProtocolInterface;
    void  *ReinstallProtocolInterface;
    void  *UninstallProtocolInterface;
    EFI_STATUS (EFIAPI *HandleProtocol)(
        EFI_HANDLE  Handle,
        EFI_GUID   *Protocol,
        void      **Interface);
    void  *Reserved;
    void  *RegisterProtocolNotify;
    void  *LocateHandle;
    void  *LocateDevicePath;
    void  *InstallConfigurationTable;

    /* Image services */
    void  *LoadImage;
    void  *StartImage;
    void  *Exit;
    void  *UnloadImage;
    EFI_STATUS (EFIAPI *ExitBootServices)(
        EFI_HANDLE ImageHandle,
        UINTN      MapKey);

    /* Misc */
    void  *GetNextMonotonicCount;
    EFI_STATUS (EFIAPI *Stall)(UINTN Microseconds);
    EFI_STATUS (EFIAPI *SetWatchdogTimer)(
        UINTN   Timeout,
        UINT64  WatchdogCode,
        UINTN   DataSize,
        CHAR16 *WatchdogData);

    /* Driver model */
    void  *ConnectController;
    void  *DisconnectController;

    /* Protocol (continued) */
    void  *OpenProtocol;
    void  *CloseProtocol;
    void  *OpenProtocolInformation;
    void  *ProtocolsPerHandle;
    EFI_STATUS (EFIAPI *LocateHandleBuffer)(
        UINT32     SearchType,
        EFI_GUID  *Protocol,
        void      *SearchKey,
        UINTN     *NoHandles,
        EFI_HANDLE **Buffer);
    EFI_STATUS (EFIAPI *LocateProtocol)(
        EFI_GUID *Protocol,
        void     *Registration,
        void    **Interface);
    void  *InstallMultipleProtocolInterfaces;
    void  *UninstallMultipleProtocolInterfaces;

    /* CRC */
    void  *CalculateCrc32;

    /* Misc (continued) */
    void  *CopyMem;
    void  *SetMem;
    void  *CreateEventEx;
} EFI_BOOT_SERVICES;

/* --- Runtime Services ------------------------------------------------- */
typedef struct _EFI_RUNTIME_SERVICES {
    UINT8  Pad0[24];
    void  *GetTime;
    void  *SetTime;
    void  *GetWakeupTime;
    void  *SetWakeupTime;
    void  *SetVirtualAddressMap;
    void  *ConvertPointer;
    void  *GetVariable;
    void  *GetNextVariableName;
    void  *SetVariable;
    void  *GetNextHighMonotonicCount;
    void  (EFIAPI *ResetSystem)(
        UINT32     ResetType,
        EFI_STATUS ResetStatus,
        UINTN      DataSize,
        void      *ResetData);
} EFI_RUNTIME_SERVICES;

#define EfiResetCold     0
#define EfiResetWarm     1
#define EfiResetShutdown 2

/* --- Configuration Table (ACPI, SMBIOS...) ---------------------------- */
typedef struct {
    EFI_GUID  VendorGuid;
    void     *VendorTable;
} EFI_CONFIGURATION_TABLE;

#define EFI_ACPI_20_TABLE_GUID \
    { 0x8868e871, 0xe4f1, 0x11d3, { 0xbc, 0x22, 0x00, 0x80, 0xc7, 0x3c, 0x88, 0x81 } }
#define ACPI_TABLE_GUID \
    { 0xeb9d2d30, 0x2d88, 0x11d3, { 0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d } }
#define EFI_SMBIOS_TABLE_GUID \
    { 0xeb9d2d31, 0x2d88, 0x11d3, { 0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d } }

/* --- System Table ----------------------------------------------------- */
typedef struct _EFI_SYSTEM_TABLE {
    UINT8                            Pad0[24];
    CHAR16                          *FirmwareVendor;
    UINT32                           FirmwareRevision;
    EFI_HANDLE                       ConsoleInHandle;
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL  *ConIn;
    EFI_HANDLE                       ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE                       StandardErrorHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    EFI_RUNTIME_SERVICES            *RuntimeServices;
    EFI_BOOT_SERVICES               *BootServices;
    UINTN                            NumberOfTableEntries;
    EFI_CONFIGURATION_TABLE         *ConfigurationTable;
} EFI_SYSTEM_TABLE;

/* --- PCI I/O Protocol (partial: only configuration reads are used) ----- */
#define EFI_PCI_IO_PROTOCOL_GUID \
    { 0x4cf5b200, 0x68b8, 0x4ca5, { 0x9e, 0xec, 0xb2, 0x3e, 0x3f, 0x50, 0x02, 0x9a } }
#define EFI_LOCATE_BY_PROTOCOL 2
#define EfiPciIoWidthUint32    2

typedef struct _EFI_PCI_IO_PROTOCOL EFI_PCI_IO_PROTOCOL;
struct _EFI_PCI_IO_PROTOCOL {
    void *PollMem;
    void *PollIo;
    struct { void *Read; void *Write; } Mem;
    struct { void *Read; void *Write; } Io;
    struct {
        EFI_STATUS (EFIAPI *Read)(EFI_PCI_IO_PROTOCOL *This, UINT32 Width,
                                  UINT32 Offset, UINTN Count, void *Buffer);
        void *Write;
    } Pci;
};

/* --- Utility macros ---------------------------------------------------- */
#define EFI_PAGE_SIZE    4096ULL
#define EFI_PAGES(bytes) (((bytes) + EFI_PAGE_SIZE - 1) / EFI_PAGE_SIZE)

/* I/O port access */
static inline void outb(UINT16 port, UINT8 val) {
    __asm__ volatile("outb %0, %1" :: "a"(val), "Nd"(port));
}
static inline UINT8 inb(UINT16 port) {
    UINT8 val;
    __asm__ volatile("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}
static inline void outw(UINT16 port, UINT16 val) {
    __asm__ volatile("outw %0, %1" :: "a"(val), "Nd"(port));
}
static inline UINT16 inw(UINT16 port) {
    UINT16 val;
    __asm__ volatile("inw %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}
static inline void outl(UINT16 port, UINT32 val) {
    __asm__ volatile("outl %0, %1" :: "a"(val), "Nd"(port));
}
static inline UINT32 inl(UINT16 port) {
    UINT32 val;
    __asm__ volatile("inl %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

/* I/O delay (write to unused port 0x80) */
static inline void io_wait(void) {
    __asm__ volatile("outb %%al, $0x80" :: "a"(0));
}

/* Read TSC (Time Stamp Counter) */
static inline UINT64 rdtsc(void) {
    UINT32 lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((UINT64)hi << 32) | lo;
}

/* MMIO access helpers */
static inline UINT32 mmio_read32(UINT64 addr) {
    return *(volatile UINT32 *)(UINTN)addr;
}
static inline void mmio_write32(UINT64 addr, UINT32 val) {
    *(volatile UINT32 *)(UINTN)addr = val;
}
static inline UINT64 mmio_read64(UINT64 addr) {
    return *(volatile UINT64 *)(UINTN)addr;
}
static inline void mmio_write64(UINT64 addr, UINT64 val) {
    *(volatile UINT64 *)(UINTN)addr = val;
}

/* CPU pause (spin-wait hint) */
static inline void cpu_pause(void) {
    __asm__ volatile("pause");
}

/* CPU halt */
static inline void cpu_hlt(void) {
    __asm__ volatile("hlt");
}

#endif /* UEFI_H */
