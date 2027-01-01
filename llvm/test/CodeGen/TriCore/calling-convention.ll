; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Reference: TriCore EABI v2.9, 2.2.3 to 2.2.5.

declare void @take_struct(ptr byval([5 x i32]), i32)
declare void @variadic(ptr, i32, ...)

; Pointers are in A4 to A7, and everything else is in D4 to D7.

; CHECK-LABEL: separate_registers:
; CHECK: ld.w %d0, [%a5]
; CHECK-NEXT: xor %d0, %d5
; CHECK-NEXT: ld.w %d1, [%a4]
; CHECK-NEXT: add %d1, %d4
; CHECK-NEXT: mul %d2, %d1, %d0
; CHECK-NEXT: ret
define i32 @separate_registers(ptr %p, i32 %a, ptr %q, i32 %b) {
  %x = load i32, ptr %p
  %y = load i32, ptr %q
  %s = add i32 %x, %a
  %t = xor i32 %y, %b
  %r = mul i32 %s, %t
  ret i32 %r
}

; A 64-bit value takes E6, and the next word fills D5.

; CHECK-LABEL: back_fill:
; CHECK: mov %d2, %d5
; CHECK-NEXT: ret
define i32 @back_fill(i32 %a, i64 %b, i32 %c) {
  ret i32 %c
}

; CHECK-LABEL: pair:
; CHECK: mov %d3, %d7
; CHECK-NEXT: mov %d2, %d6
; CHECK-NEXT: ret
define i64 @pair(i32 %a, i64 %b) {
  ret i64 %b
}

; The fifth word is the first one on the stack.

; CHECK-LABEL: stack_word:
; CHECK: ld.w %d2, [%sp]4
; CHECK-NEXT: ret
define i32 @stack_word(i32 %a, i32 %b, i32 %c, i32 %d, i32 %e, i32 %f) {
  ret i32 %f
}

; A 64-bit value is never divided between a register and the stack.

; CHECK-LABEL: stack_pair:
; CHECK: ld.w %d2, [%sp]
; CHECK-NEXT: ld.w %d3, [%sp]4
; CHECK-NEXT: ret
define i64 @stack_pair(i32 %a, i32 %b, i32 %c, i64 %d) {
  ret i64 %d
}

; CHECK-LABEL: return_pointer:
; CHECK: mov.aa %a2, %a5
; CHECK-NEXT: ret
define ptr @return_pointer(ptr %a, ptr %b) {
  ret ptr %b
}

; CHECK-LABEL: stack_pointer_argument:
; CHECK: ld.w %d0, [%sp]
; CHECK-NEXT: mov.a %a2, %d0
; CHECK-NEXT: ld.w %d2, [%a2]
; CHECK-NEXT: ret
define i32 @stack_pointer_argument(ptr %a, ptr %b, ptr %c, ptr %d, ptr %e) {
  %r = load i32, ptr %e
  ret i32 %r
}

; The address of a large result is the first pointer argument.

; CHECK-LABEL: return_memory:
; CHECK: ld.w %d0, [%a5]8
; CHECK-NEXT: st.w [%a4]8, %d0
; CHECK-NEXT: ld.w %d0, [%a5]4
; CHECK-NEXT: st.w [%a4]4, %d0
; CHECK-NEXT: ld.w %d0, [%a5]
; CHECK-NEXT: st.w [%a4], %d0
; CHECK-NEXT: ret
define [3 x i32] @return_memory(ptr %p) {
  %r = load [3 x i32], ptr %p
  ret [3 x i32] %r
}

; The caller makes the copy.

; CHECK-LABEL: pass_struct:
; CHECK: sub.a %sp, 24
; CHECK-NEXT: .cfi_def_cfa_offset 24
; CHECK-NEXT: ld.w %d0, [%a4]16
; CHECK-NEXT: st.w [%sp]20, %d0
; CHECK-NEXT: ld.w %d0, [%a4]12
; CHECK-NEXT: st.w [%sp]16, %d0
; CHECK-NEXT: ld.w %d0, [%a4]8
; CHECK-NEXT: st.w [%sp]12, %d0
; CHECK-NEXT: ld.w %d0, [%a4]4
; CHECK-NEXT: st.w [%sp]8, %d0
; CHECK-NEXT: ld.w %d0, [%a4]
; CHECK-NEXT: st.w [%sp]4, %d0
; CHECK-NEXT: lea %a4, [%sp]4
; CHECK-NEXT: mov %d4, 1
; CHECK-NEXT: call take_struct
; CHECK-NEXT: ret
define void @pass_struct(ptr %p) {
  call void @take_struct(ptr byval([5 x i32]) %p, i32 1)
  ret void
}

; Variable arguments are on the stack.

; CHECK-LABEL: call_variadic:
; CHECK: sub.a %sp, 16
; CHECK-NEXT: .cfi_def_cfa_offset 16
; CHECK-NEXT: mov %d0, 0
; CHECK-NEXT: st.w [%sp]8, %d0
; CHECK-NEXT: mov %d0, 3
; CHECK-NEXT: st.w [%sp]4, %d0
; CHECK-NEXT: mov %d0, 2
; CHECK-NEXT: st.w [%sp], %d0
; CHECK-NEXT: mov %d4, 1
; CHECK-NEXT: call variadic
; CHECK-NEXT: ret
define void @call_variadic(ptr %p) {
  call void (ptr, i32, ...) @variadic(ptr %p, i32 1, i32 2, i64 3)
  ret void
}

; CHECK-LABEL: read_variadic:
; CHECK: sub.a %sp, 8
; CHECK-NEXT: .cfi_def_cfa_offset 8
; CHECK-NEXT: lea %a2, [%sp]12
; CHECK-NEXT: mov.d %d0, %a2
; CHECK-NEXT: st.w [%sp]4, %d0
; CHECK-NEXT: ld.w %d2, [%sp]8
; CHECK-NEXT: ret
define i32 @read_variadic(i32 %n, ...) {
  %ap = alloca ptr
  call void @llvm.va_start(ptr %ap)
  %r = va_arg ptr %ap, i32
  ret i32 %r
}

; CALL saves the upper context, so nothing is saved here.

; CHECK-LABEL: value_across_call:
; CHECK: mov %d15, %d4
; CHECK-NEXT: mov %d0, 0
; CHECK-NEXT: mov.a %a4, %d0
; CHECK-NEXT: mov %d4, 0
; CHECK-NEXT: call variadic
; CHECK-NEXT: mov %d2, %d15
; CHECK-NEXT: ret
define i32 @value_across_call(i32 %a) {
  call void @variadic(ptr null, i32 0)
  ret i32 %a
}

; CHECK-LABEL: indirect:
; CHECK: calli %a4
; CHECK-NEXT: ret
define i32 @indirect(ptr %f, i32 %a) {
  %r = call i32 %f(i32 %a)
  ret i32 %r
}

; The caller does not have to extend a small argument on the stack.
; CHECK-LABEL: small_on_stack:
; CHECK-DAG: ld.b %d{{[0-9]+}}, [%sp]0
; CHECK-DAG: ld.bu %d{{[0-9]+}}, [%sp]4
; CHECK-DAG: ld.h %d{{[0-9]+}}, [%sp]8
; CHECK-DAG: ld.hu %d{{[0-9]+}}, [%sp]12
define i32 @small_on_stack(i64, i64, i8 signext %a, i8 zeroext %b, i16 signext %c, i16 zeroext %d) {
  %w = sext i8 %a to i32
  %x = zext i8 %b to i32
  %y = sext i16 %c to i32
  %z = zext i16 %d to i32
  %s = add i32 %w, %x
  %t = mul i32 %s, %y
  %u = xor i32 %t, %z
  ret i32 %u
}
