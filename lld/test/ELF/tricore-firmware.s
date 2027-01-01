# REQUIRES: tricore
## The pieces that a firmware image needs: memory regions with separate load
## addresses, an archive, a weak default, garbage collection, a partial link
## and a repeatable result.
## Reference: TC-LD-007, TC-LD-008, TC-LD-010.

# RUN: rm -rf %t && split-file %s %t && cd %t
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj start.s -o start.o
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj lib.s -o lib.o
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj unused.s -o unused.o
# RUN: llvm-ar rcs lib.a lib.o unused.o

# RUN: ld.lld -m elf32tricore -T fw.ld --gc-sections start.o lib.a -Map=1.map -o 1.elf
# RUN: ld.lld -m elf32tricore -T fw.ld --gc-sections start.o lib.a -Map=2.map -o 2.elf
# RUN: cmp 1.elf 2.elf
# RUN: cmp 1.map 2.map
# RUN: llvm-readelf -h -l -s 1.elf | FileCheck %s --implicit-check-not=dead --implicit-check-not=unused
# RUN: llvm-objdump -d --no-show-raw-insn 1.elf | FileCheck %s --check-prefix=DIS
# RUN: llvm-objdump -s -j .data 1.elf | FileCheck %s --check-prefix=DATA

# CHECK:     Entry point address: 0x80000000
# CHECK:     Flags: 0x100000
# CHECK:     LOAD {{.*}} 0x80000000 0x80000000
# CHECK:     LOAD {{.*}} 0x70000000 0x800000
# CHECK-DAG: 80000000 {{.*}} _start
# CHECK-DAG: 70000000 {{.*}} value
# CHECK-DAG: FUNC GLOBAL {{.*}} handler

# DIS-LABEL: <_start>:
# DIS-NEXT:  movh.a %a2, 0x7000
# DIS-NEXT:  lea %a2, [%a2]0x0
# DIS-NEXT:  call {{.*}} <handler>
# DIS-LABEL: <handler>:
# DIS-NEXT:  mov %d2, 0x1
# DATA:      70000000 00000080

## The partial link keeps the relocations, and the final result is the same.
# RUN: ld.lld -r start.o lib.o -o r.o
# RUN: llvm-readelf -r r.o | FileCheck %s --check-prefix=REL
# RUN: ld.lld -T fw.ld --gc-sections r.o -o 3.elf
# RUN: llvm-objdump -d --no-show-raw-insn 3.elf | FileCheck %s --check-prefix=DIS
# REL-DAG: R_TRICORE_HI {{.*}} value + 0
# REL-DAG: R_TRICORE_LO2 {{.*}} value + 0
# REL-DAG: R_TRICORE_24REL {{.*}} handler + 0
# REL-DAG: R_TRICORE_32ABS {{.*}} _start + 0

#--- start.s
.text
.globl _start
.type _start, @function
_start:
  movh.a %a2, hi:value
  lea %a2, [%a2]lo:value
  call handler
  j _start
.section .text.dead,"ax",@progbits
.globl dead
dead:
  ret
.section .text.handler,"ax",@progbits
.weak default
default:
  ret

#--- lib.s
.section .text.handler,"ax",@progbits
.globl handler
.type handler, @function
handler:
  mov %d2, 1
  ret
.data
.globl value
value:
  .word _start

#--- unused.s
.globl unused
unused:
  ret

#--- fw.ld
OUTPUT_FORMAT("elf32-tricore")
OUTPUT_ARCH(tricore)
ENTRY(_start)
MEMORY {
  flash (rx) : ORIGIN = 0x80000000, LENGTH = 2M
  ram (rw)   : ORIGIN = 0x70000000, LENGTH = 64K
}
SECTIONS {
  .text : { *(.text .text.*) } > flash
  .data : ALIGN(4) { *(.data) } > ram AT> flash
}
