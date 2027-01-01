# REQUIRES: tricore
## The linker defines the base symbols in the middle of the 64 KiB range and
## keeps .sdata and .sbss together.
## Reference: TriCore EABI v2.9, 4.3.

# RUN: rm -rf %t && split-file %s %t && cd %t
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj a.s -o a.o

# RUN: ld.lld a.o -o a
# RUN: llvm-readelf -S -s a | FileCheck %s --check-prefix=SEC
# RUN: llvm-objdump -d --no-show-raw-insn a | FileCheck %s
# SEC:      .data
# SEC-NEXT: .sdata PROGBITS [[#%x,SDATA:]]
# SEC-NEXT: .sbss
# SEC-NEXT: .bss
# SEC-DAG:  {{0*}}[[#SDATA+0x8000]] 0 NOTYPE GLOBAL DEFAULT {{.*}} _SMALL_DATA_
# SEC-DAG:  _LITERAL_DATA_
# CHECK:      ld.w %d0, [%a0]-0x8000
# CHECK-NEXT: ld.w %d0, [%a0]-0x7ffc
# CHECK-NEXT: ld.w %d0, [%a1]-0x8000

## A linker script can choose the base.
# RUN: ld.lld -T a.ld a.o -o b
# RUN: llvm-objdump -d --no-show-raw-insn b | FileCheck %s --check-prefix=SCRIPT
# SCRIPT:      ld.w %d0, [%a0]0x0
# SCRIPT-NEXT: ld.w %d0, [%a0]0x4
# SCRIPT-NEXT: ld.w %d0, [%a1]-0x4

## Nothing defines a base for A8. GNU as uses relocation 13 for "mov".
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj bad.s -o bad.o
# RUN: not ld.lld --threads=1 bad.o -o bad 2>&1 | FileCheck %s --check-prefix=ERR
# ERR:      error: bad.o:(.text+0x0): relocation R_TRICORE_16A8 needs a symbol for the value of base register %a8
# ERR-NEXT: error: bad.o:(.text+0x4): relocation R_TRICORE_16LI needs an instruction with base register %a1

#--- a.s
.globl _start
_start:
  ld.w %d0, [%a0]sm:x
  ld.w %d0, [%a0]sm:y
  ld.w %d0, [%a1]sm:z
.data
  .word 0
.bss
  .space 4
.section .sdata,"aw",@progbits
x: .word 1
.section .sbss,"aw",@nobits
y: .space 4
.section .ldata,"a",@progbits
z: .word 2

#--- a.ld
SECTIONS {
  .text 0x80000000 : { *(.text) }
  .ldata : { *(.ldata) _SMALL_DATA2_ = .; }
  .data 0x70000000 : { *(.data) }
  .sdata : { _SMALL_DATA_ = .; *(.sdata) }
  .sbss : { *(.sbss) }
}

#--- bad.s
.globl _start
_start:
  ld.w %d0, [%a8]-1
  .reloc 0, R_TRICORE_16A8, _start
  mov %d0, 0x1230
  .reloc 4, R_TRICORE_16LI, _start
