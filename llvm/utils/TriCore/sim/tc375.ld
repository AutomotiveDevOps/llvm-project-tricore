/* Memory of CPU0 of a TC375. Variables and the stack are in its DSPR. */
ENTRY(_start)
MEMORY {
  flash (rx) : ORIGIN = 0x80000000, LENGTH = 3M
  dspr (rw) : ORIGIN = 0x70000000, LENGTH = 240K
}
SECTIONS {
  .text : { *(.text.start) *(.text .text.*) } > flash
  .rodata : ALIGN(8) { *(.rodata .rodata.*) } > flash
  .data : ALIGN(8) {
    __data_start = .;
    *(.data .data.*)
    . = ALIGN(8);
    __data_end = .;
  } > dspr AT> flash
  __data_load = LOADADDR(.data);
  .bss (NOLOAD) : ALIGN(8) {
    __bss_start = .;
    *(.bss .bss.*) *(COMMON)
    . = ALIGN(8);
    __bss_end = .;
  } > dspr
  /* A context save area is 64 bytes. Each active call needs one. */
  .csa (NOLOAD) : ALIGN(64) {
    __csa_start = .;
    . += 32K;
    __csa_end = .;
  } > dspr
  __stack_end = ORIGIN(dspr) + LENGTH(dspr);
  /* A program can define its own tables. */
  PROVIDE(__trap_vectors = trap_vectors);
  PROVIDE(__interrupt_vectors = trap_vectors);
}
