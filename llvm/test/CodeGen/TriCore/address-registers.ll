; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Pointers stay in address registers.
; Reference: plans/20270101_214109_tricore-firmware-fixes.md; TC-CG-002, TC-CG-005.

; CHECK-LABEL: chain:
; CHECK-NOT: mov
; CHECK: ld.a %a[[#P:]], [%a4]4
; CHECK-NEXT: ld.a %a[[#Q:]], [%a[[#P]]]8
; CHECK-NEXT: ld.w %d2, [%a[[#Q]]]12
; CHECK-NEXT: ret
define i32 @chain(ptr %p) {
  %a = getelementptr i8, ptr %p, i32 4
  %q = load ptr, ptr %a
  %b = getelementptr i8, ptr %q, i32 8
  %r = load ptr, ptr %b
  %c = getelementptr i8, ptr %r, i32 12
  %v = load i32, ptr %c
  ret i32 %v
}

; A loop over a list, which ends at a null pointer.
; CHECK-LABEL: length:
; CHECK-NOT: mov.a
; CHECK-NOT: mov.d
; CHECK: ld.a %a4, [%a4]
; CHECK: jnz.a %a4
; CHECK: ret
define i32 @length(ptr %p) {
entry:
  %empty = icmp eq ptr %p, null
  br i1 %empty, label %exit, label %loop
loop:
  %node = phi ptr [ %p, %entry ], [ %next, %loop ]
  %n = phi i32 [ 0, %entry ], [ %m, %loop ]
  %m = add i32 %n, 1
  %next = load ptr, ptr %node
  %end = icmp eq ptr %next, null
  br i1 %end, label %exit, label %loop
exit:
  %r = phi i32 [ 0, %entry ], [ %m, %loop ]
  ret i32 %r
}

; A pointer that is stored.
; CHECK-LABEL: unlink:
; CHECK-NOT: mov
; CHECK: st.a
; CHECK: st.a
; CHECK: ret
define void @unlink(ptr %item) {
  %np = getelementptr i8, ptr %item, i32 4
  %next = load ptr, ptr %np
  %pp = getelementptr i8, ptr %item, i32 8
  %prev = load ptr, ptr %pp
  %a = getelementptr i8, ptr %next, i32 8
  store ptr %prev, ptr %a
  %b = getelementptr i8, ptr %prev, i32 4
  store ptr %next, ptr %b
  ret void
}

; An element of 20 bytes that is used twice.
; CHECK-LABEL: element:
; CHECK: mul %d[[#I:]], %d4, 20
; CHECK-NEXT: addsc.a %a[[#E:]], %a4, %d[[#I]], 0
; CHECK-NOT: mov.a
; CHECK: ret
define i32 @element(ptr %p, i32 %i) {
  %e = getelementptr [20 x i8], ptr %p, i32 %i
  %a = load i32, ptr %e
  %f = getelementptr i8, ptr %e, i32 8
  store i32 %a, ptr %f
  ret i32 %a
}

; LD.A needs word alignment.
; CHECK-LABEL: packed:
; CHECK-NOT: ld.a
; CHECK: mov.a
; CHECK: ret
define i32 @packed(ptr %p) {
  %q = load ptr, ptr %p, align 2
  %v = load i32, ptr %q
  ret i32 %v
}

; A number stays in a data register.
; CHECK-LABEL: number:
; CHECK: ld.w %d[[#V:]], [%a4]
; CHECK-NEXT: add %d2, %d[[#V]], 1
; CHECK-NEXT: st.w [%a4], %d2
; CHECK-NEXT: ret
define i32 @number(ptr %p) {
  %v = load i32, ptr %p
  %w = add i32 %v, 1
  store i32 %w, ptr %p
  ret i32 %w
}
