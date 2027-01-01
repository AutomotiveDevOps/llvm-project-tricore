; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Atomic operations up to one word use CMPSWAP.W, SWAP.W and SWAPMSK.W, with
; DSYNC for the order. Larger ones are library calls.
; Reference: TC-EXT-010, TC-EXT-012.

; CHECK-LABEL: xchg:
; CHECK: mov %d2, %d4
; CHECK-NEXT: dsync
; CHECK-NEXT: swap.w [%a4]0, %d2
; CHECK-NEXT: dsync
; CHECK-NEXT: ret
define i32 @xchg(ptr %p, i32 %v) {
  %r = atomicrmw xchg ptr %p, i32 %v seq_cst
  ret i32 %r
}

; CHECK-LABEL: or:
; CHECK: mov %d2, %d4
; CHECK-NEXT: mov %d3, %d2
; CHECK-NEXT: swapmsk.w [%a4]16, %e2
; CHECK: ret
define i32 @or(ptr %p, i32 %v) {
  %q = getelementptr i32, ptr %p, i32 4
  %r = atomicrmw or ptr %q, i32 %v monotonic
  ret i32 %r
}

; CHECK-LABEL: and:
; CHECK: mov %d2, %d4
; CHECK-NEXT: nor %d3, %d2, 0
; CHECK-NEXT: swapmsk.w [%a4]0, %e2
; CHECK-NEXT: dsync
; CHECK: ret
define i32 @and(ptr %p, i32 %v) {
  %r = atomicrmw and ptr %p, i32 %v acquire
  ret i32 %r
}

; CHECK-LABEL: add:
; CHECK: ld.w %d2, [%a4]
; CHECK: mov %d1, %d2
; CHECK-NEXT: add %d0, %d1, %d4
; CHECK-NEXT: mov %e2, %d1, %d0
; CHECK-NEXT: cmpswap.w [%a4]0, %e2
; CHECK-NEXT: jne %d2, %d1, {{.LBB[0-9_]+}}
; CHECK: ret
define i32 @add(ptr %p, i32 %v) {
  %r = atomicrmw add ptr %p, i32 %v monotonic
  ret i32 %r
}

; CHECK-LABEL: xchg8:
; CHECK: mov.d %d0, %a4
; CHECK-NEXT: sh %d1, %d0, 3
; CHECK-NEXT: and %d1, %d1, 24
; CHECK-NEXT: mov %d2, 255
; CHECK-NEXT: sh %d3, %d2, %d1
; CHECK-NEXT: and %d4, %d4, 255
; CHECK-NEXT: sh %d2, %d4, %d1
; CHECK-NEXT: andn %d0, %d0, 3
; CHECK-NEXT: mov.a %a2, %d0
; CHECK-NEXT: swapmsk.w [%a2]0, %e2
; CHECK-NEXT: rsub %d0, %d1, 0
; CHECK-NEXT: sh %d2, %d2, %d0
; CHECK-NEXT: ret
define i8 @xchg8(ptr %p, i8 %v) {
  %r = atomicrmw xchg ptr %p, i8 %v monotonic
  ret i8 %r
}

; CHECK-LABEL: or16:
; CHECK: extr.u %d0, %d4, 0, 16
; CHECK-NEXT: mov.d %d1, %a4
; CHECK-NEXT: sh %d2, %d1, 3
; CHECK-NEXT: and %d2, %d2, 24
; CHECK-NEXT: sh %d4, %d0, %d2
; CHECK-NEXT: mov %d5, %d4
; CHECK-NEXT: andn %d0, %d1, 3
; CHECK-NEXT: mov.a %a2, %d0
; CHECK-NEXT: swapmsk.w [%a2]0, %e4
; CHECK-NEXT: rsub %d0, %d2, 0
; CHECK-NEXT: sh %d2, %d4, %d0
; CHECK-NEXT: ret
define i16 @or16(ptr %p, i16 %v) {
  %r = atomicrmw or ptr %p, i16 %v monotonic
  ret i16 %r
}

; CHECK-LABEL: add16:
; CHECK: extr.u %d1, %d4, 0, 16
; CHECK-NEXT: mov.d %d4, %a4
; CHECK-NEXT: sh %d0, %d4, 3
; CHECK-NEXT: and %d0, %d0, 24
; CHECK-NEXT: sh %d1, %d1, %d0
; CHECK-NEXT: mov.u %d2, 65535
; CHECK-NEXT: sh %d2, %d2, %d0
; CHECK-NEXT: nor %d3, %d2, 0
; CHECK-NEXT: andn %d4, %d4, 3
; CHECK-NEXT: mov.a %a2, %d4
; CHECK-NEXT: ld.w %d4, [%a2]
; CHECK: mov %d7, %d4
; CHECK-NEXT: and %d4, %d7, %d3
; CHECK-NEXT: add %d5, %d7, %d1
; CHECK-NEXT: and %d5, %d2
; CHECK-NEXT: or %d6, %d4, %d5
; CHECK-NEXT: mov %e4, %d7, %d6
; CHECK-NEXT: cmpswap.w [%a2]0, %e4
; CHECK-NEXT: jne %d4, %d7, {{.LBB[0-9_]+}}
; CHECK: rsub %d0
; CHECK-NEXT: sh %d2, %d4, %d0
; CHECK-NEXT: ret
define i16 @add16(ptr %p, i16 %v) {
  %r = atomicrmw add ptr %p, i16 %v monotonic
  ret i16 %r
}

; CHECK-LABEL: cas:
; CHECK: mov %d0, %d5
; CHECK-NEXT: mov %d1, %d4
; CHECK-NEXT: dsync
; CHECK-NEXT: mov %e2, %d1, %d0
; CHECK-NEXT: cmpswap.w [%a4]0, %e2
; CHECK-NEXT: eq %d0, %d2, %d1
; CHECK-NEXT: dsync
; CHECK: mov %d3, %d0
; CHECK-NEXT: ret
define { i32, i1 } @cas(ptr %p, i32 %e, i32 %n) {
  %r = cmpxchg ptr %p, i32 %e, i32 %n acq_rel monotonic
  ret { i32, i1 } %r
}

; CHECK-LABEL: l8:
; CHECK: ld.bu %d2, [%a4]
; CHECK-NEXT: dsync
; CHECK-NEXT: ret
define i8 @l8(ptr %p) {
  %r = load atomic i8, ptr %p acquire, align 1
  ret i8 %r
}

; CHECK-LABEL: s32:
; CHECK: dsync
; CHECK-NEXT: st.w [%a4], %d4
; CHECK-NEXT: dsync
; CHECK-NEXT: ret
define void @s32(ptr %p, i32 %v) {
  store atomic i32 %v, ptr %p seq_cst, align 4
  ret void
}

; CHECK-LABEL: fadd:
; CHECK: ld.w %d1, [%a4]
; CHECK: add.f %d0, %d1, %d4
; CHECK-NEXT: mov %d5, %d1
; CHECK-NEXT: mov %e2, %d1, %d0
; CHECK-NEXT: cmpswap.w [%a4]0, %e2
; CHECK-NEXT: mov %d1, %d2
; CHECK-NEXT: jne %d2, %d5, {{.LBB[0-9_]+}}
; CHECK: ret
define float @fadd(ptr %p, float %v) {
  %r = atomicrmw fadd ptr %p, float %v monotonic
  ret float %r
}

; CHECK-LABEL: l64:
; CHECK: mov %d4, 0
; CHECK-NEXT: call __atomic_load_8
; CHECK-NEXT: ret
define i64 @l64(ptr %p) {
  %r = load atomic i64, ptr %p monotonic, align 8
  ret i64 %r
}

; CHECK-LABEL: sig:
; CHECK: ret
define void @sig() {
  fence syncscope("singlethread") seq_cst
  ret void
}

; CHECK-LABEL: loc:
; CHECK: lea %sp, [%sp]-1200
; CHECK-NEXT: .cfi_def_cfa_offset 1200
; CHECK-NEXT: mov %d15, 1
; CHECK-NEXT: mov.aa %a4, %sp
; CHECK-NEXT: swap.w [%a4]0, %d15
; CHECK-NEXT: call use
; CHECK-NEXT: mov %d2, %d15
; CHECK-NEXT: ret
define i32 @loc() {
  %p = alloca [300 x i32]
  %r = atomicrmw xchg ptr %p, i32 1 monotonic
  call void @use(ptr %p)
  ret i32 %r
}
declare void @use(ptr)
declare void @llvm.tricore.ldmst(ptr, i32, i32)
declare i32 @llvm.tricore.swapmsk.w(ptr, i32, i32)

; CHECK-LABEL: intr:
; CHECK: ldmst [%a4]0, %e4
; CHECK-NEXT: swapmsk.w [%a4]0, %e4
; CHECK-NEXT: mov %d2, %d4
; CHECK-NEXT: ret
define i32 @intr(ptr %p, i32 %v, i32 %m) {
  call void @llvm.tricore.ldmst(ptr %p, i32 %v, i32 %m)
  %r = call i32 @llvm.tricore.swapmsk.w(ptr %p, i32 %v, i32 %m)
  ret i32 %r
}
