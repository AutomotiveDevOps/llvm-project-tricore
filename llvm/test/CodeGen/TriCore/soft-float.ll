; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Floating-point values are in data registers and use library functions.

; CHECK-LABEL: mul:
; CHECK: mov %d15, %d5
; CHECK-NEXT: mov %d8, %d4
; CHECK-NEXT: mov %d4, %d6
; CHECK-NEXT: call __extendsfdf2
; CHECK-NEXT: mov %d4, %d8
; CHECK-NEXT: mov %d5, %d15
; CHECK-NEXT: mov %d6, %d2
; CHECK-NEXT: mov %d7, %d3
; CHECK-NEXT: call __muldf3
; CHECK-NEXT: ret
define double @mul(double %a, float %b) {
  %x = fpext float %b to double
  %r = fmul double %a, %x
  ret double %r
}

; CHECK-LABEL: less:
; CHECK: call __ltsf2
; CHECK-NEXT: lt %d2, %d2, 0
; CHECK-NEXT: ret
define i1 @less(float %a, float %b) {
  %r = fcmp olt float %a, %b
  ret i1 %r
}
