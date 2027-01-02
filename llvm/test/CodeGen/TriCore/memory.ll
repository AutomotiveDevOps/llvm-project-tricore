; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Addresses and memory accesses.

@g = global i32 7
@arr = global [10 x i32] zeroinitializer

; CHECK-LABEL: loadg:
; CHECK: movh.a %a2, hi:g
; CHECK-NEXT: ld.w %d2, [%a2]lo:g
; CHECK-NEXT: ret
define i32 @loadg() {
  %r = load i32, ptr @g
  ret i32 %r
}

; CHECK-LABEL: storearr:
; CHECK: movh.a %a2, hi:arr
; CHECK-NEXT: lea %a2, [%a2]lo:arr
; CHECK-NEXT: addsc.a %a2, %a2, %d4, 2
; CHECK-NEXT: st.w [%a2], %d5
; CHECK-NEXT: ret
define void @storearr(i32 %i, i32 %v) {
  %p = getelementptr [10 x i32], ptr @arr, i32 0, i32 %i
 store i32 %v, ptr %p
  ret void
}

; CHECK-LABEL: addr:
; CHECK: movh.a %a2, hi:arr+12
; CHECK-NEXT: lea %a2, [%a2]lo:arr+12
; CHECK-NEXT: ret
define ptr @addr() {
  ret ptr getelementptr (i8, ptr @arr, i32 12)
}

; CHECK-LABEL: idx:
; CHECK: addsc.a %a2, %a4, %d4, 1
; CHECK-NEXT: ld.hu %d2, [%a2]0
; CHECK-NEXT: ret
define i16 @idx(ptr %p, i32 %i) {
  %q = getelementptr i16, ptr %p, i32 %i
  %r = load i16, ptr %q
  ret i16 %r
}

; CHECK-LABEL: mmio:
; CHECK: movh.a %a2, 61443
; CHECK-NEXT: st.w [%a2]16384, %d4
; CHECK-NEXT: ret
define void @mmio(i32 %v) { store volatile i32 %v, ptr inttoptr (i32 4026744832 to ptr)
  ret void
}

; CHECK-LABEL: fence:
; CHECK: dsync
; CHECK-NEXT: ret
define void @fence() { fence seq_cst
  ret void
}

; CHECK-LABEL: atom:
; CHECK: dsync
; CHECK: cmpswap.w [%a4]0, %e
; CHECK: jne
; CHECK: dsync
; CHECK: ret
define i32 @atom(ptr %p) {
  %r = atomicrmw add ptr %p, i32 1 seq_cst
  ret i32 %r
}

; A volatile word with halfword alignment is one access, and another one is
; split. Reference: plans/20270101_214109_tricore-firmware-fixes.md; TC-CG-005, TC-IR-006.
; CHECK-LABEL: volatile2:
; CHECK: ld.w %d2, [%a4]
; CHECK-NEXT: st.w [%a5], %d2
; CHECK-NEXT: ret
define i32 @volatile2(ptr %p, ptr %q) {
  %v = load volatile i32, ptr %p, align 2
  store volatile i32 %v, ptr %q, align 2
  ret i32 %v
}

; CHECK-LABEL: plain2:
; CHECK-NOT: ld.w
; CHECK: ret
define i32 @plain2(ptr %p) {
  %v = load i32, ptr %p, align 2
  ret i32 %v
}
