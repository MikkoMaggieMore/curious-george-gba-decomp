/* Links the reconstructed C++ into a playable ROM (make rom).
 *
 * 0x08000000  the original ROM, kept whole as data (tools/rom/blob.s), with
 *             its entry branch pointed at our crt0. Graphics, sound, level
 *             data and the read-only tables the code addresses directly stay
 *             at their original addresses.
 * 0x08400000  the compiled code, read-only data and the .data load image.
 * IWRAM       .data, the IWRAM code (the sound mixers, the sprite engine's
 *             per-frame routines, memset/memcpy), .bss, then the stacks
 *             (0x03007da0 down); HardwareInit clears 0x03000000..0x03007ba0.
 *             The original kept its globals and allocation table in IWRAM
 *             too: the 32-bit, wait-free bus makes the per-frame work fit
 *             the frame.
 * EWRAM       the heap, all of it (the original heap ended at 0x02040000
 *             too).
 */
OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_start)

MEMORY {
    ROM   (rx)  : ORIGIN = 0x08000000, LENGTH = 32M
    EWRAM (rwx) : ORIGIN = 0x02000000, LENGTH = 256K
    IWRAM (rwx) : ORIGIN = 0x03000000, LENGTH = 0x7ba0
}

SECTIONS {
    .blob 0x08000000 : {
        KEEP(*(.rom_entry))
        KEEP(*(.blob))
    } > ROM
    ASSERT(SIZEOF(.blob) == 0x400000, "build/base.bin must be the 4 MiB original ROM")

    .text 0x08400000 : {
        KEEP(*(.crt0))
        *(.text .text.* .gnu.linkonce.t.*)
        *(.glue_7 .glue_7t .vfp11_veneer .v4_bx)
    } > ROM

    .rodata : ALIGN(4) {
        *(.rodata .rodata.* .gnu.linkonce.r.*)
    } > ROM

    .init_array : ALIGN(4) {
        __ctors_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __ctors_end = .;
    } > ROM
    .fini_array : ALIGN(4) {
        __dtors_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*)))
        KEEP(*(.fini_array))
        __dtors_end = .;
    } > ROM
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > ROM

    /* The section copy list CopyInitSections walks (ROM 0x0804f8c0 in the
       original): source, destination, destination end; zero-terminated. */
    .copy_table : ALIGN(4) {
        __copy_table = .;
        LONG(LOADADDR(.data))
        LONG(ADDR(.data))
        LONG(ADDR(.data) + SIZEOF(.data))
        LONG(LOADADDR(.iwram))
        LONG(ADDR(.iwram))
        LONG(ADDR(.iwram) + SIZEOF(.iwram))
        LONG(0) LONG(0) LONG(0)
    } > ROM

    .data : ALIGN(4) {
        *(.data .data.* .gnu.linkonce.d.*)
        . = ALIGN(4);
    } > IWRAM AT > ROM

    /* IWRAM_CODE functions and IWRAM data (the mixers, as in the original). */
    .iwram : ALIGN(4) {
        *(.iwram .iwram.*)
        . = ALIGN(4);
    } > IWRAM AT > ROM

    .iwram_bss (NOLOAD) : ALIGN(4) {
        *(.iwram_bss .iwram_bss.*)
        . = ALIGN(4);
    } > IWRAM

    .bss (NOLOAD) : ALIGN(4) {
        *(.bss .bss.* .gnu.linkonce.b.* COMMON)
        . = ALIGN(4);
    } > IWRAM
    /* Room for the stacks: the system stack grows down from 0x03007da0. */
    ASSERT(ADDR(.bss) + SIZEOF(.bss) <= 0x03004000, "IWRAM contents leave too little stack")

    __heap_start = ORIGIN(EWRAM);
    __heap_end   = ORIGIN(EWRAM) + LENGTH(EWRAM);
    ASSERT(__heap_end - __heap_start >= 0x30000, "heap too small")

    /* Hardware and BIOS. */
    _ZN4game13gBiosIrqFlagsE = 0x03007ff8;   /* game::gBiosIrqFlags */

    /* Read-only tables in the original ROM. */
    _ZN4game9kSinTableE          = 0x083daadc;
    _ZN4game9kTanTableE          = 0x083dacdc;
    _ZN4game10kSqrtTableE        = 0x083db0dc;
    _ZN4game10kLevelInfoE        = 0x0806abf8;
    _ZN4game19kHealthGaugeSpritesE = 0x0806c640;
    _ZN4game16kPlayerHitDamageE  = 0x0806ada0;
    _ZN4game18kPortraitResourcesE = 0x0806c0d4;

    /DISCARD/ : { *(.comment) *(.note*) }
}
