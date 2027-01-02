; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s
;
; Plans: 13@plans/20270101_223954_array-loops-post-increment.md

target triple = "tricore"

@m = global [16 x [16 x i32]] zeroinitializer

; The access advances the pointer, and JNED counts and jumps.
define i32 @dot(ptr %p, ptr %q, i32 %n) {
; CHECK-LABEL: dot:
; CHECK: [[L:\.LBB[0-9_]+]]:
; CHECK: ld.h %d{{[0-9]+}}, [%a{{[0-9]+}}+]{{$}}
; CHECK-NEXT: ld.h %d{{[0-9]+}}, [%a{{[0-9]+}}+]{{$}}
; CHECK-NEXT: madd
; CHECK-NEXT: jned %d{{[0-9]+}}, 1, [[L]]
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s1, %loop ]
  %pp = getelementptr inbounds i16, ptr %p, i32 %i
  %a = load i16, ptr %pp, align 2
  %qq = getelementptr inbounds i16, ptr %q, i32 %i
  %b = load i16, ptr %qq, align 2
  %ae = sext i16 %a to i32
  %be = sext i16 %b to i32
  %mul = mul i32 %ae, %be
  %s1 = add i32 %s, %mul
  %i1 = add nuw i32 %i, 1
  %c = icmp eq i32 %i1, %n
  br i1 %c, label %exit, label %loop
exit:
  ret i32 %s1
}

; Every size and extension. A step that is not the size needs 32 bits.
define ptr @load_s8(ptr %p, ptr %o) {
; CHECK-LABEL: load_s8:
; CHECK: ld.b %d[[#V:]], [%a2+]1{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i8, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 1
  %e = sext i8 %x to i32
  store i32 %e, ptr %o
  ret ptr %p1
}

define ptr @load_u8(ptr %p, ptr %o) {
; CHECK-LABEL: load_u8:
; CHECK: ld.bu %d[[#V:]], [%a2+]{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i8, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 1
  %e = zext i8 %x to i32
  store i32 %e, ptr %o
  ret ptr %p1
}

define ptr @load_s16(ptr %p, ptr %o) {
; CHECK-LABEL: load_s16:
; CHECK: ld.h %d[[#V:]], [%a2+]{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i16, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 2
  %e = sext i16 %x to i32
  store i32 %e, ptr %o
  ret ptr %p1
}

define ptr @load_u16(ptr %p, ptr %o) {
; CHECK-LABEL: load_u16:
; CHECK: ld.hu %d[[#V:]], [%a2+]2{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i16, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 2
  %e = zext i16 %x to i32
  store i32 %e, ptr %o
  ret ptr %p1
}

define ptr @load_u16_back(ptr %p, ptr %o) {
; CHECK-LABEL: load_u16_back:
; CHECK: ld.hu %d[[#V:]], [%a2+]-2{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i16, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 -2
  %e = zext i16 %x to i32
  store i32 %e, ptr %o
  ret ptr %p1
}

define ptr @load_32(ptr %p, ptr %o) {
; CHECK-LABEL: load_32:
; CHECK: ld.w %d[[#V:]], [%a2+]{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i32, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 4
  store i32 %x, ptr %o
  ret ptr %p1
}

define ptr @load_32_far(ptr %p, ptr %o) {
; CHECK-LABEL: load_32_far:
; CHECK: ld.w %d[[#V:]], [%a2+]-512{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load i32, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 -512
  store i32 %x, ptr %o
  ret ptr %p1
}

define ptr @load_float(ptr %p, ptr %o) {
; CHECK-LABEL: load_float:
; CHECK: ld.w %d[[#V:]], [%a2+]{{$}}
; CHECK: st.w [%a5], %d[[#V]]
  %x = load float, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 4
  store float %x, ptr %o
  ret ptr %p1
}

define ptr @store_8(ptr %p, i8 %v) {
; CHECK-LABEL: store_8:
; CHECK: st.b [%a2+], %d4
  store i8 %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 1
  ret ptr %p1
}

define ptr @store_16(ptr %p, i16 %v) {
; CHECK-LABEL: store_16:
; CHECK: st.h [%a2+], %d4
  store i16 %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 2
  ret ptr %p1
}

define ptr @store_32(ptr %p, i32 %v) {
; CHECK-LABEL: store_32:
; CHECK: st.w [%a2+], %d4
  store i32 %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 4
  ret ptr %p1
}

define ptr @store_32_far(ptr %p, i32 %v) {
; CHECK-LABEL: store_32_far:
; CHECK: st.w [%a2+]511, %d4
  store i32 %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 511
  ret ptr %p1
}

define ptr @store_float(ptr %p, float %v) {
; CHECK-LABEL: store_float:
; CHECK: st.w [%a2+], %d4
  store float %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 4
  ret ptr %p1
}

; A volatile access is still one access.
define ptr @volatile(ptr %p) {
; CHECK-LABEL: volatile:
; CHECK: ld.w %d{{[0-9]+}}, [%a2+]{{$}}
; CHECK-NEXT: ret
  %x = load volatile i32, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 4
  ret ptr %p1
}

; The step has 10 bits with a sign.
define ptr @step_too_large(ptr %p, i32 %v) {
; CHECK-LABEL: step_too_large:
; CHECK-NOT: +]
; CHECK: ret
  store i32 %v, ptr %p
  %p1 = getelementptr i8, ptr %p, i32 512
  ret ptr %p1
}

; Elements at a constant distance share the address of the array.
define i32 @elements(i32 %i) {
; CHECK-LABEL: elements:
; CHECK: movh.a %a2, hi:m
; CHECK-NEXT: lea %a2, [%a2]lo:m
; CHECK-NEXT: addsc.a %a2, %a2, %d{{[0-9]+}}, 0
; CHECK-NOT: movh.a
; CHECK-DAG: ld.w %d{{[0-9]+}}, [%a2]12
; CHECK-DAG: ld.w %d{{[0-9]+}}, [%a2]36
  %a = getelementptr inbounds [16 x [16 x i32]], ptr @m, i32 0, i32 %i, i32 3
  %b = getelementptr inbounds [16 x [16 x i32]], ptr @m, i32 0, i32 %i, i32 9
  %x = load i32, ptr %a
  %y = load i32, ptr %b
  %s = add i32 %x, %y
  ret i32 %s
}

; One element at a constant offset keeps the offset in the symbol.
define i32 @element() {
; CHECK-LABEL: element:
; CHECK: movh.a %a2, hi:m+12
; CHECK-NEXT: ld.w %d2, [%a2]lo:m+12
  %x = load i32, ptr getelementptr inbounds ([16 x [16 x i32]], ptr @m, i32 0, i32 0, i32 3)
  ret i32 %x
}
