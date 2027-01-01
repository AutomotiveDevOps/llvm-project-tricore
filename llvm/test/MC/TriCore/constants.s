## Specifiers and addresses without a symbol are resolved in the assembler.

# RUN: llvm-mc -triple=tricore -mcpu=tc375 -filetype=obj %s -o %t
# RUN: llvm-objdump -d -r %t | FileCheck %s

# CHECK-NOT: R_TRICORE
# CHECK:     7b d0 23 11 movh %d1, 0x123d
  movh    %d1, hi:0x123cabcd
# CHECK-NEXT: 1b d1 bc 1a addi %d1, %d1, -0x5433
  addi    %d1, %d1, lo:0x123cabcd
# CHECK-NEXT: d9 22 8d fa lea %a2, [%a2]-0x5433
  lea     %a2, [%a2]lo:0x123cabcd
# CHECK-NEXT: 85 f1 10 00 ld.w %d1, 0xf0000010
  ld.w    %d1, 0xf0000010
# CHECK-NEXT: 9d a0 80 00 ja 0xa0000100
  ja      0xa0000100
