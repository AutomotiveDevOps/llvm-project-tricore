## Every operand that accepts a symbol, with the relocation of the EABI.
## Reference: TriCore EABI v2.9, relocation type table; TC-MC-009.

# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %s -o %t
# RUN: llvm-readobj -h -r %t | FileCheck %s

## EF_TRICORE_V1_6_2
# CHECK:      Flags [ (0x100000)
# CHECK:      Section {{.*}} .rela.text {
# CHECK-NEXT:   0x0 R_TRICORE_24REL ext 0x0
# CHECK-NEXT:   0x4 R_TRICORE_24REL ext 0x4
# CHECK-NEXT:   0x8 R_TRICORE_24ABS ext 0x0
# CHECK-NEXT:   0xC R_TRICORE_15REL ext 0x0
# CHECK-NEXT:   0x10 R_TRICORE_15REL ext 0x0
# CHECK-NEXT:   0x14 R_TRICORE_18ABS ext 0x8
# CHECK-NEXT:   0x18 R_TRICORE_HI ext 0x0
# CHECK-NEXT:   0x1C R_TRICORE_LO2 ext 0x0
# CHECK-NEXT:   0x20 R_TRICORE_HI ext 0x0
# CHECK-NEXT:   0x24 R_TRICORE_LO ext 0x0
# CHECK-NEXT:   0x28 R_TRICORE_16SM ext 0x0
# CHECK-NEXT:   0x2C R_TRICORE_10SM ext 0x0
# CHECK-NEXT:   0x30 R_TRICORE_32ABS ext 0x0
# CHECK-NEXT:   0x34 R_TRICORE_32REL ext 0x0
# CHECK-NEXT: }

  call    ext
  j       ext+4
  calla   ext
  jeq     %d1, %d2, ext
## The 16-bit forms have no relocation, so the instruction gets longer.
  jnz     %d15, ext
  ld.w    %d1, ext+8
  movh.a  %a2, hi:ext
  lea     %a2, [%a2]lo:ext
  movh    %d1, hi:ext
  addi    %d1, %d1, lo:ext
  ld.w    %d1, [%a0]sm:ext
  ld.d    %e2, [%a0]sm:ext
  .word   ext
  .word   ext-.
