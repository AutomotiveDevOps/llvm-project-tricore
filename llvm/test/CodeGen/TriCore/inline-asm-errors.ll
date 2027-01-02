; RUN: split-file %s %t
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/odd.ll 2>&1 | FileCheck %t/odd.ll
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/small.ll 2>&1 | FileCheck %t/small.ll
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/address.ll 2>&1 | FileCheck %t/address.ll
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/single-a.ll 2>&1 | FileCheck %t/single-a.ll
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/single-h.ll 2>&1 | FileCheck %t/single-h.ll
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/immediate.ll 2>&1 | FileCheck %t/immediate.ll

; A mistake in an operand of inline assembly is an error.
; Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md, "Operands"; TC-IR-008.

;--- odd.ll
; CHECK: error: could not allocate input reg for constraint '{d5}'
define void @f(i32 %x) {
  call void asm sideeffect "#", "{d5}"(i64 0)
  ret void
}

;--- small.ll
; CHECK: error: could not allocate input reg for constraint '{e4}'
define void @f(i32 %x) {
  call void asm sideeffect "#", "{e4}"(i32 0)
  ret void
}

;--- address.ll
; CHECK: error: could not allocate input reg for constraint 'a'
define void @f(i32 %x) {
  call void asm sideeffect "#", "a"(i64 0)
  ret void
}

;--- single-a.ll
; CHECK: error: invalid operand in inline asm
define void @f(i32 %x) {
  call void asm sideeffect "# ${0:A}", "d"(i32 %x)
  ret void
}

;--- single-h.ll
; CHECK: error: invalid operand in inline asm
define void @f(i32 %x) {
  call void asm sideeffect "# ${0:H}", "d"(i32 %x)
  ret void
}

;--- immediate.ll
; CHECK: error: invalid operand in inline asm
define void @f(i32 %x) {
  call void asm sideeffect "# ${0:A}", "i"(i32 1)
  ret void
}
