/* Linker script: đặt kernel ở đâu trong bộ nhớ */
OUTPUT_FORMAT(elf64-x86-64)
ENTRY(boot_entry)

PHDRS
{
    limine_requests PT_LOAD;
    text            PT_LOAD;
    rodata          PT_LOAD;
    data            PT_LOAD;
}

SECTIONS
{
    /* Kernel nằm ở 2 GiB cuối của không gian địa chỉ ảo (higher half).
       Bắt buộc khi biên dịch với -mcmodel=kernel. */
    . = 0xffffffff80000000;

    /* Các mốc này để kernel tự map từng phần của mình với quyền riêng */
    __image_start = .;

    /* Các "request" gửi cho Limine, gom về một chỗ */
    .limine_requests : {
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
    } :limine_requests

    . = ALIGN(CONSTANT(MAXPAGESIZE));
    __text_start = .;
    .text : { *(.text .text.*) } :text

    . = ALIGN(CONSTANT(MAXPAGESIZE));
    __rodata_start = .;
    .rodata : { *(.rodata .rodata.*) } :rodata

    . = ALIGN(CONSTANT(MAXPAGESIZE));
    __data_start = .;
    /* Phép gán ". = ALIGN" giữ section này lại kể cả khi rỗng,
       để segment data không bị đặt nhầm ở địa chỉ 0 */
    .data : {
        *(.data .data.*)
        . = ALIGN(8);
    } :data

    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    } :data

    . = ALIGN(CONSTANT(MAXPAGESIZE));
    __image_end = .;

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note .note.*)
    }
}
