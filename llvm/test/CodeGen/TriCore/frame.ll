; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; RET restores the stack pointer, so there is no code at the end of a function.

declare void @use(ptr)

; CHECK-LABEL: small:
; CHECK: sub.a %sp, 16
; CHECK-NEXT: .cfi_def_cfa_offset 16
; CHECK-NEXT: lea %a4, [%sp]4
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @small() {
  %p = alloca [3 x i32]
  call void @use(ptr %p)
  ret void
}

; CHECK-LABEL: medium:
; CHECK: lea %sp, [%sp]-4000
; CHECK-NEXT: .cfi_def_cfa_offset 4000
; CHECK-NEXT: mov.aa %a4, %sp
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @medium() {
  %p = alloca [1000 x i32]
  call void @use(ptr %p)
  ret void
}

; CHECK-LABEL: large:
; CHECK: movh.a %a15, 2
; CHECK-NEXT: lea %a15, [%a15]-31064
; CHECK-NEXT: sub.a %sp, %sp, %a15
; CHECK-NEXT: .cfi_def_cfa_offset 100008
; CHECK-NEXT: lea %a4, [%sp]8
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @large() {
  %p = alloca [100000 x i8]
  call void @use(ptr %p)
  ret void
}

; CHECK-LABEL: dynamic:
; CHECK: mov.aa %a14, %sp
; CHECK-NEXT: .cfi_def_cfa_register %a14
; CHECK-NEXT: add %d0, %d4, 7
; CHECK-NEXT: andn %d0, %d0, 7
; CHECK-NEXT: mov.d %d1, %sp
; CHECK-NEXT: sub %d0, %d1, %d0
; CHECK-NEXT: mov.a %sp, %d0
; CHECK-NEXT: mov.a %a4, %d0
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @dynamic(i32 %n) {
  %p = alloca i8, i32 %n
  call void @use(ptr %p)
  ret void
}

; CHECK-LABEL: realigned:
; CHECK: mov.aa %a14, %sp
; CHECK-NEXT: .cfi_def_cfa_register %a14
; CHECK-NEXT: lea %a15, [%sp]-64
; CHECK-NEXT: mov.d %d15, %a15
; CHECK-NEXT: insert %d15, %d15, 0, 0, 6
; CHECK-NEXT: mov.a %sp, %d15
; CHECK-NEXT: mov.aa %a4, %sp
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @realigned() {
  %p = alloca i32, align 64
  call void @use(ptr %p)
  ret void
}

; A13 addresses the local variables.

; CHECK-LABEL: realigned_dynamic:
; CHECK: mov.aa %a14, %sp
; CHECK-NEXT: .cfi_def_cfa_register %a14
; CHECK-NEXT: lea %a15, [%sp]-64
; CHECK-NEXT: mov.d %d15, %a15
; CHECK-NEXT: insert %d15, %d15, 0, 0, 6
; CHECK-NEXT: mov.a %sp, %d15
; CHECK-NEXT: mov.aa %a13, %sp
; CHECK-NEXT: add %d0, %d4, 7
; CHECK-NEXT: andn %d0, %d0, 7
; CHECK-NEXT: mov.d %d1, %sp
; CHECK-NEXT: sub %d0, %d1, %d0
; CHECK-NEXT: mov.a %sp, %d0
; CHECK-NEXT: mov.a %a4, %d0
; CHECK-NEXT: call use
; CHECK-NEXT: mov.aa %a4, %a13
; CHECK-NEXT: call use
; CHECK-NEXT: ret
define void @realigned_dynamic(i32 %n) {
  %p = alloca i32, align 64
  %q = alloca i8, i32 %n
  call void @use(ptr %q)
  call void @use(ptr %p)
  ret void
}

; The slot is more than 32 KiB away from the stack pointer.

; CHECK-LABEL: far_slot:
; CHECK: movh.a %a15, 1
; CHECK-NEXT: lea %a15, [%a15]-15528
; CHECK-NEXT: sub.a %sp, %sp, %a15
; CHECK-NEXT: .cfi_def_cfa_offset 50008
; CHECK-NEXT: mov %d0, 1
; CHECK-NEXT: addih.a %a2, %sp, 1
; CHECK-NEXT: st.w [%a2]-15532, %d0
; CHECK-NEXT: lea %a4, [%sp]4
; CHECK-NEXT: call use
; CHECK-NEXT: addih.a %a2, %sp, 1
; CHECK-NEXT: ld.w %d2, [%a2]-15532
; CHECK-NEXT: ret
define i32 @far_slot() {
  %p = alloca i32
  %q = alloca [50000 x i8]
  store volatile i32 1, ptr %p
  call void @use(ptr %q)
  %r = load volatile i32, ptr %p
  ret i32 %r
}

; CHECK-LABEL: frame_address:
; CHECK: mov.aa %a14, %sp
; CHECK-NEXT: .cfi_def_cfa_register %a14
; CHECK-NEXT: mov.d %d0, %a14
; CHECK-NEXT: mov.a %a2, %d0
; CHECK-NEXT: ret
define ptr @frame_address() {
  %r = call ptr @llvm.frameaddress.p0(i32 0)
  ret ptr %r
}

; CHECK-LABEL: return_address:
; CHECK: mov.aa %a2, %a11
; CHECK-NEXT: ret
define ptr @return_address() {
  %r = call ptr @llvm.returnaddress(i32 0)
  ret ptr %r
}
