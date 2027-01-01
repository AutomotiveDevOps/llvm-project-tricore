; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs -code-model=large < %s | FileCheck %s

; Calls go through a register.

declare void @f()

; CHECK-LABEL: call:
; CHECK: movh.a %a2, hi:f
; CHECK-NEXT: lea %a2, [%a2]lo:f
; CHECK-NEXT: calli %a2
; CHECK-NEXT: ret
define void @call() {
  call void @f()
  ret void
}
