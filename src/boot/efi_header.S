.section .pe_header, "a"

dos_header:
    .ascii "MZ"                     // DOS Magic
    .skip 58                        // Unused DOS header fields
    .long pe_header - dos_header    // Offset to PE signature (0x3C)

pe_header:
    .ascii "PE\0\0"                 // PE Signature
    .short 0x8664                   // Machine: IMAGE_FILE_MACHINE_AMD64
    .short 3                        // NumberOfSections (.text, .reloc and .bss)
    .long 0                         // TimeDateStamp
    .long 0                         // PointerToSymbolTable
    .long 0                         // NumberOfSymbols
    .short optional_header_end - optional_header // SizeOfOptionalHeader
    .short 0x0206                   // Characteristics: EXECUTABLE_IMAGE | LINE_NUMS_STRIPPED | DEBUG_STRIPPED

optional_header:
    .short 0x020B                   // Magic: PE32+ (64-bit)
    .byte 0x02                      // MajorLinkerVersion
    .byte 0x1E                      // MinorLinkerVersion
    .long _text_size                // SizeOfCode
    .long 0                         // SizeOfInitializedData
    .long _bss_size                 // SizeOfUninitializedData
    .long efi_main - dos_header     // AddressOfEntryPoint (RVA)
    .long _text_start - dos_header  // BaseOfCode

    // Windows-Specific Fields (PE32+)
    .quad 0x0000000000400000        // ImageBase
    .long 0x1000                    // SectionAlignment (4096 bytes)
    .long 0x1000                    // FileAlignment (4096 bytes)
    .short 0                        // MajorOperatingSystemVersion
    .short 0                        // MinorOperatingSystemVersion
    .short 0                        // MajorImageVersion
    .short 0                        // MinorImageVersion
    .short 0                        // MajorSubsystemVersion
    .short 0                        // MinorSubsystemVersion
    .long 0                         // Win32VersionValue
    .long _image_end - dos_header   // SizeOfImage (aligned to SectionAlignment)
    .long _text_start - dos_header  // SizeOfHeaders (aligned to FileAlignment)
    .long 0                         // CheckSum
    .short 10                       // Subsystem: IMAGE_SUBSYSTEM_EFI_APPLICATION (10)
    .short 0                        // DllCharacteristics
    .quad 0x100000                  // SizeOfStackReserve
    .quad 0x10000                   // SizeOfStackCommit
    .quad 0x100000                  // SizeOfHeapReserve
    .quad 0x10000                   // SizeOfHeapCommit
    .long 0                         // LoaderFlags
    .long 6                         // NumberOfRvaAndSizes

    // Data Directories (6 entries)
    .quad 0                         // 0: Export Table
    .quad 0                         // 1: Import Table
    .quad 0                         // 2: Resource Table
    .quad 0                         // 3: Exception Table
    .quad 0                         // 4: Certificate Table
    .long _reloc_start - dos_header // 5: Base Relocation Table RVA
    .long _reloc_data_size          //    Base Relocation Table Size (exact: no trailing empty block)
optional_header_end:

section_table:
    // Section 1: .text (Code + Rodata + initialised Data)
    .ascii ".text\0\0\0"
    .long _text_size                // VirtualSize
    .long _text_start - dos_header  // VirtualAddress (RVA)
    .long _text_size                // SizeOfRawData
    .long _text_start - dos_header  // PointerToRawData
    .long 0                         // PointerToRelocations
    .long 0                         // PointerToLinenumbers
    .short 0                        // NumberOfRelocations
    .short 0                        // NumberOfLinenumbers
    .long 0xE0000020                // Characteristics: CODE | EXECUTE | READ | WRITE

    // Section 2: .reloc (Dummy valid relocation block for UEFI loader)
    .ascii ".reloc\0\0"
    .long _reloc_data_size          // VirtualSize (real data size)
    .long _reloc_start - dos_header // VirtualAddress (RVA)
    .long _reloc_size               // SizeOfRawData
    .long _reloc_start - dos_header // PointerToRawData
    .long 0                         // PointerToRelocations
    .long 0                         // PointerToLinenumbers
    .short 0                        // NumberOfRelocations
    .short 0                        // NumberOfLinenumbers
    .long 0x42000040                // Characteristics: INITIALIZED_DATA | DISCARDABLE | READ

    // Section 3: .bss (zero-initialised data, memory only, no bytes in the file)
    .ascii ".bss\0\0\0\0"
    .long _bss_size                 // VirtualSize
    .long _bss_start - dos_header   // VirtualAddress (RVA)
    .long 0                         // SizeOfRawData (nothing in the file)
    .long 0                         // PointerToRawData
    .long 0                         // PointerToRelocations
    .long 0                         // PointerToLinenumbers
    .short 0                        // NumberOfRelocations
    .short 0                        // NumberOfLinenumbers
    .long 0xC0000080                // Characteristics: UNINITIALIZED_DATA | READ | WRITE

// Minimal valid Base Relocation Block (required by strict UEFI PE loaders like VMware)
.section .pe_reloc, "a"
reloc_block:
    .long 0x1000                    // Page RVA (_text_start offset)
    .long 12                        // Block Size (8-byte header + 2 entries of 2 bytes)
    .short 0                        // IMAGE_REL_BASED_ABSOLUTE (noop)
    .short 0                        // IMAGE_REL_BASED_ABSOLUTE (padding)
.section .note.GNU-stack,"",@progbits
