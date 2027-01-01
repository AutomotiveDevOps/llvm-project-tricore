# REQUIRES: tricore
## The value and the field of every relocation that TC1.6.2 uses. Each field
## holds ones before the link, which the linker has to overwrite.
## Reference: TriCore EABI v2.9, 4.4.1 and 4.4.2; TC-LD-003.

# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %s -o %t.o
# RUN: ld.lld %t.o -o %t --image-base=0 -Ttext=0x80000000 \
# RUN:   --section-start=.rodata=0x90000000 \
# RUN:   --defsym=abs=0xd0001234 --defsym=hi=0x7000a9b8 --defsym=fn=0xa01ffffe \
# RUN:   --defsym=_SMALL_DATA_=0x70008000 --defsym=sd=0x70001234 \
# RUN:   --defsym=_LITERAL_DATA_=0x80008000 --defsym=lit=0x8000fffc \
# RUN:   --defsym=_SMALL_DATA3_=0x60000000 --defsym=a8=0x60000100 \
# RUN:   --defsym=_SMALL_DATA4_=0x50000000 --defsym=a9=0x4fffff00
# RUN: llvm-objdump -d --no-show-raw-insn --no-print-imm-hex %t | FileCheck %s
# RUN: llvm-objdump -s -j .rodata %t | FileCheck %s --check-prefix=WORD

.macro rel type, sym
  .reloc .-4, \type, \sym
.endm

.globl _start
_start:
# CHECK-LABEL: <_start>:
# CHECK-NEXT: j 0x80000010
# CHECK-NEXT: nop
# CHECK-NEXT: ja 0xa01ffffe
# CHECK-NEXT: jeq %d1, %d2, 0x80000000
# CHECK-NEXT: nop
## j
  .word 0xffffff1d
  rel R_TRICORE_24REL, _start+16
  nop
  ja 0xf01ffffe
  rel R_TRICORE_24ABS, fn
  jeq %d1, %d2, .+0x7ffe
  rel R_TRICORE_15REL, _start
  nop

## 0x7000a9b8 - 0xffffa9b8 = 0x70010000
# CHECK-NEXT: movh %d3, 28673
# CHECK-NEXT: addi %d3, %d3, -22088
# CHECK-NEXT: movh.a %a3, 28673
# CHECK-NEXT: lea %a3, [%a3]-22088
# CHECK-NEXT: ld.w %d4, 0xd0001234
# CHECK-NEXT: ld.w %d4, 0xd0001238
  movh %d3, 0xffff
  rel R_TRICORE_HI, hi
  addi %d3, %d3, -1
  rel R_TRICORE_LO, hi
  movh.a %a3, 0xffff
  rel R_TRICORE_HI, hi
  lea %a3, [%a3]-1025
  rel R_TRICORE_LO2, hi
  ld.w %d4, 0xf0003fff
  rel R_TRICORE_18ABS, abs
  ld.w %d4, 0xf0003fff
  rel R_TRICORE_18ABS, abs+4

# CHECK-NEXT: ld.w %d5, [%a0]-28108
# CHECK-NEXT: ld.d %e6, [%a0]-512
# CHECK-NEXT: ld.w %d5, [%a1]32764
# CHECK-NEXT: ld.d %e6, [%a1]508
# CHECK-NEXT: ld.w %d5, [%a8]256
# CHECK-NEXT: ld.d %e6, [%a8]257
# CHECK-NEXT: ld.w %d5, [%a9]-256
# CHECK-NEXT: ld.d %e6, [%a9]-255
  ld.w %d5, [%a0]-1025
  rel R_TRICORE_16SM, sd
  ld.d %e6, [%a0]-1
  rel R_TRICORE_10SM, sd+0x6bcc
  ld.w %d5, [%a1]-1025
  rel R_TRICORE_16LI, lit
  ld.d %e6, [%a1]-1
  rel R_TRICORE_10LI, lit-0x7e00
  ld.w %d5, [%a8]-1025
  rel R_TRICORE_16A8, a8
  ld.d %e6, [%a8]-1
  rel R_TRICORE_10A8, a8+1
  ld.w %d5, [%a9]-1025
  rel R_TRICORE_16A9, a9
  ld.d %e6, [%a9]-1
  rel R_TRICORE_10A9, a9+1

## GNU as uses the small data relocation with other base registers.
# CHECK-NEXT: ld.w %d5, [%a1]32764
  ld.w %d5, [%a1]sm:lit

.section .rodata,"a",@progbits
## 0xd0001234 - 0x90000008 = 0x4000122c
# WORD: 90000000 341200d0 441200d0 2c120040
.globl word
word:
  .word abs, abs+0x10, abs-.
