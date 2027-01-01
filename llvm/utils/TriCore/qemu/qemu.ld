/* Memory of the tricore_testboard machine of QEMU. */
ENTRY(_start)
MEMORY {
  code (rx) : ORIGIN = 0x80000000, LENGTH = 2M
  data (rw) : ORIGIN = 0xa1000000, LENGTH = 4M
  dspr (rw) : ORIGIN = 0xd0000000, LENGTH = 48K
}
SECTIONS {
  .text : { *(.text.start) *(.text .text.*) } > code
  .rodata : { *(.rodata .rodata.*) } > code
  .data : ALIGN(8) { *(.data .data.*) } > data
  .bss (NOLOAD) : ALIGN(8) {
    __bss_start = .;
    *(.bss .bss.*) *(COMMON)
    . = ALIGN(8);
    __bss_end = .;
  } > data
  /* A context save area is 64 bytes. Each active call needs one. */
  .csa (NOLOAD) : ALIGN(64) {
    __csa_start = .;
    . += 32K;
    __csa_end = .;
  } > dspr
  __stack_end = ORIGIN(data) + LENGTH(data);
}
