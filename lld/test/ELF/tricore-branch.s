# REQUIRES: tricore
## A branch is relative when it reaches, then absolute when the target is in
## the first 2 MiB of a segment, and otherwise goes through a thunk.
## Reference: TriCore EABI v2.9, 2.5.2; TC-LD-009.

# RUN: rm -rf %t && split-file %s %t && cd %t
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj a.s -o a.o

# RUN: ld.lld a.o -o near --image-base=0 -Ttext=0x81000000 --defsym=f=0x80000000 --defsym=g=0x8200000a
# RUN: llvm-objdump -d --no-show-raw-insn near | FileCheck %s --check-prefix=NEAR
# NEAR-LABEL: <_start>:
# NEAR-NEXT:  81000000: call 0x80000000
# NEAR-NEXT:  81000004: fcall 0x80000004
# NEAR-NEXT:  81000008: jl 0x80000008
# NEAR-NEXT:  8100000c: j 0x8200000a 
# NEAR-NOT:   Thunk

# RUN: ld.lld a.o -o abs --image-base=0 -Ttext=0x81000000 --defsym=f=0xa01ffff0 --defsym=g=0xc0000000
# RUN: llvm-objdump -d --no-show-raw-insn abs | FileCheck %s --check-prefix=ABS
# ABS-LABEL: <_start>:
# ABS-NEXT:  81000000: calla 0xa01ffff0
# ABS-NEXT:  81000004: fcalla 0xa01ffff4
# ABS-NEXT:  81000008: jla 0xa01ffff8
# ABS-NEXT:  8100000c: ja 0xc0000000 
# ABS-NOT:   Thunk

## Calls to the same place share a thunk, and the addend is part of the place.
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj far.s -o far.o
# RUN: ld.lld far.o -o far --image-base=0 -Ttext=0x81000000 --defsym=f=0xa0209abc
# RUN: llvm-objdump -d --no-show-raw-insn far | FileCheck %s --check-prefix=FAR
# FAR-LABEL: <_start>:
# FAR-NEXT:  81000000: call 0x8100001a <__TriCoreThunk_f>
# FAR-NEXT:  81000004: jl 0x8100001a <__TriCoreThunk_f>
# FAR-NEXT:  81000008: j 0x81000010 <__TriCoreThunk_f>
# FAR-NEXT:  8100000c: nop
# FAR-NEXT:  8100000e: nop
# FAR-EMPTY:
# FAR-NEXT:  <__TriCoreThunk_f>:
# FAR-NEXT:  81000010: movh.a %a12, 0xa021
# FAR-NEXT:  81000014: lea %a12, [%a12]-0x6540
# FAR-NEXT:  81000018: ji %a12
# FAR-EMPTY:
# FAR-NEXT:  <__TriCoreThunk_f>:
# FAR-NEXT:  8100001a: movh.a %a12, 0xa021
# FAR-NEXT:  8100001e: lea %a12, [%a12]-0x6544
# FAR-NEXT:  81000022: ji %a12

## FCALL does not save A12, so it must not use a thunk. An odd target is an
## error and not a thunk.
# RUN: not ld.lld --threads=1 a.o -o bad --image-base=0 -Ttext=0x81000000 --defsym=f=0xa0200000 \
# RUN:   --defsym=g=0xa0200001 2>&1 | FileCheck %s --check-prefix=ERR --implicit-check-not=error:
# ERR: error: a.o:(.text+0x4): relocation R_TRICORE_24REL out of range: 522190848 is not in [-16777216, 16777215]; references 'f'
# ERR: error: a.o:(.text+0xc): relocation R_TRICORE_24REL out of range: 522190837 is not in [-16777216, 16777215]; references 'g'
# ERR: error: a.o:(.text+0xc): improper alignment for relocation R_TRICORE_24REL

## A call to an undefined weak symbol goes to address 0.
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj weak.s -o weak.o
# RUN: ld.lld weak.o -o weak --image-base=0 -Ttext=0x81000000
# RUN: llvm-objdump -d --no-show-raw-insn weak | FileCheck %s --check-prefix=WEAK
# WEAK: 81000000: calla 0x0

#--- a.s
.globl _start
_start:
  call f
  fcall f+4
  jl f+8
  j g

#--- far.s
.globl _start
_start:
  call f
  jl f
  j f+4
  nop
  nop

#--- weak.s
.weak w
.globl _start
_start:
  call w
