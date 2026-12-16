OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)
ENTRY(efi_main)

SECTIONS
{
    . = 0x0;

    .pe_header : {
        KEEP(*(.pe_header))
        . = ALIGN(0x1000);
    }

    _text_start = .;
    .text : {
        *(.text .text.*)
        *(.rodata .rodata.*)
        *(.data .data.*)
        . = ALIGN(0x1000);
    }
    _text_end = .;
    _text_size = _text_end - _text_start;

    _reloc_start = .;
    .pe_reloc : {
        _reloc_data_start = .;
        KEEP(*(.pe_reloc))
        _reloc_data_end = .;
        . = ALIGN(0x1000);
    }
    _reloc_end = .;
    _reloc_size = _reloc_end - _reloc_start;         /* size in the file (aligned) */
    _reloc_data_size = _reloc_data_end - _reloc_data_start;  /* real size of the relocation data */

    /* Zero-initialised data: lives in memory only, takes no space in the .EFI file.
     * The firmware loader zero-fills it (VirtualSize > SizeOfRawData = 0). */
    _bss_start = .;
    .bss (NOLOAD) : {
        *(.bss .bss.* COMMON)
        . = ALIGN(0x1000);
    }
    _bss_end = .;
    _bss_size = _bss_end - _bss_start;

    _image_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
        *(.interp)
        *(.dynamic)
        *(.dynsym)
        *(.dynstr)
        *(.gnu.hash)
        *(.hash)
        *(.rela.*)
    }
}