## .reloc accepts every relocation name of the EABI and the generic names.
## Reference: TriCore EABI v2.9, 4.4.2.

# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %s -o %t
# RUN: llvm-readobj -r %t | FileCheck %s
# RUN: not llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj --defsym ERR=1 %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=ERR

# CHECK:      0x0 R_TRICORE_NONE - 0x0
# CHECK-NEXT: 0x0 R_TRICORE_32ABS ext 0x0
# CHECK-NEXT: 0x0 R_TRICORE_10LI ext 0x4
# CHECK-NEXT: 0x4 R_TRICORE_16A8 ext 0x0
# CHECK-NEXT: 0x4 R_TRICORE_PCPTEXT ext 0x0
.reloc 0, BFD_RELOC_NONE
.reloc 0, BFD_RELOC_32, ext
.reloc 0, R_TRICORE_10LI, ext+4
.reloc 4, R_TRICORE_16A8, ext
.reloc 4, R_TRICORE_PCPTEXT, ext
  .word 0, 0

.ifdef ERR
# ERR: [[#@LINE+1]]:11: error: unknown relocation name
.reloc 0, R_TRICORE_18, ext
.endif
