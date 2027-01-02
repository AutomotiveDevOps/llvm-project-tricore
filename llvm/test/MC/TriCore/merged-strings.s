# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %s -o - | llvm-readobj -r - | FileCheck %s

# GNU ld does not correct a reference to a merged string if it uses the symbol
# of the section.
# Reference: plans/20270101_214109_tricore-firmware-fixes.md; TC-ELF-004.

# CHECK: R_TRICORE_HI .Lsecond 0x0
# CHECK: R_TRICORE_LO2 .Lsecond 0x0
# CHECK: R_TRICORE_HI .data 0x4
# CHECK: R_TRICORE_32ABS .Lsecond 0x0
# CHECK: R_TRICORE_32ABS .debug_str 0x2

  movh.a %a2, hi:.Lsecond
  lea %a2, [%a2]lo:.Lsecond
  movh.a %a2, hi:.Ldata

  .section .pointers,"a",@progbits
  .word .Lsecond

  .section .debug_info,"",@progbits
  .word .Ldebug

  .data
  .word 0
.Ldata:
  .word 0

  .section .rodata.str1.1,"aMS",@progbits,1
  .asciz "a"
.Lsecond:
  .asciz "b"

  .section .debug_str,"MS",@progbits,1
  .asciz "c"
.Ldebug:
  .asciz "d"
