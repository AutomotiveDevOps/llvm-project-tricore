; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Conditional branches reach 32 KiB, and J reaches 16 MiB.

; CHECK-LABEL: near:
; CHECK: jge %d4, %d5, .LBB{{[0-9]+}}_2
; CHECK: .zero 30000
; CHECK: mov %d2, 1
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: mov %d2, 2
; CHECK-NEXT: ret
define i32 @near(i32 %a, i32 %b) {
  %c = icmp slt i32 %a, %b
  br i1 %c, label %x, label %y
x:
  call void asm sideeffect ".space 30000", ""()
  ret i32 1
y:
  ret i32 2
}

; CHECK-LABEL: far:
; CHECK: jlt %d4, %d5, .LBB{{[0-9]+}}_1
; CHECK-NEXT: j .LBB{{[0-9]+}}_2
; CHECK-NEXT: .LBB{{[0-9]+}}_1:
; CHECK: .zero 40000
; CHECK: mov %d2, 1
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: mov %d2, 2
; CHECK-NEXT: ret
define i32 @far(i32 %a, i32 %b) {
  %c = icmp slt i32 %a, %b
  br i1 %c, label %x, label %y
x:
  call void asm sideeffect ".space 40000", ""()
  ret i32 1
y:
  ret i32 2
}

; CHECK-LABEL: far_bit:
; CHECK: jz.t %d4, 5, .LBB{{[0-9]+}}_1
; CHECK-NEXT: j .LBB{{[0-9]+}}_2
; CHECK-NEXT: .LBB{{[0-9]+}}_1:
; CHECK: .zero 40000
; CHECK: mov %d2, 1
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: mov %d2, 2
; CHECK-NEXT: ret
define i32 @far_bit(i32 %a) {
  %b = and i32 %a, 32
  %c = icmp eq i32 %b, 0
  br i1 %c, label %x, label %y
x:
  call void asm sideeffect ".space 40000", ""()
  ret i32 1
y:
  ret i32 2
}

; CHECK-LABEL: very_far:
; CHECK: jlt %d4, %d5, .LBB{{[0-9]+}}_1
; CHECK: movh.a %a2, hi:.LBB{{[0-9]+}}_2
; CHECK-NEXT: lea %a2, [%a2]lo:.LBB{{[0-9]+}}_2
; CHECK-NEXT: ji %a2
; CHECK-NEXT: .LBB{{[0-9]+}}_1:
; CHECK: .zero 17000000
; CHECK: mov %d2, 1
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: mov %d2, 2
; CHECK-NEXT: ret
define i32 @very_far(i32 %a, i32 %b) {
  %c = icmp slt i32 %a, %b
  br i1 %c, label %x, label %y
x:
  call void asm sideeffect ".space 17000000", ""()
  ret i32 1
y:
  ret i32 2
}
