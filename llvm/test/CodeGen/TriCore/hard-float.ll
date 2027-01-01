; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Single precision uses the FPU. CMP.F sets bit 0 for less, bit 1 for equal,
; bit 2 for greater and bit 3 for unordered.
; Reference: TC-EXT-002, TC-EXT-004.

; CHECK-LABEL: add:
; CHECK: add.f %d2, %d4, %d5
; CHECK-NEXT: ret
define float @add(float %a, float %b) {
  %r = fadd float %a, %b
  ret float %r
}

; CHECK-LABEL: sub:
; CHECK: sub.f %d2, %d4, %d5
; CHECK-NEXT: ret
define float @sub(float %a, float %b) {
  %r = fsub float %a, %b
  ret float %r
}

; CHECK-LABEL: mul:
; CHECK: mul.f %d2, %d4, %d5
; CHECK-NEXT: ret
define float @mul(float %a, float %b) {
  %r = fmul float %a, %b
  ret float %r
}

; CHECK-LABEL: div:
; CHECK: div.f %d2, %d4, %d5
; CHECK-NEXT: ret
define float @div(float %a, float %b) {
  %r = fdiv float %a, %b
  ret float %r
}
declare float @llvm.fma.f32(float, float, float)
declare float @llvm.fmuladd.f32(float, float, float)

; CHECK-LABEL: fma:
; CHECK: madd.f %d2, %d6, %d4, %d5
; CHECK-NEXT: ret
define float @fma(float %a, float %b, float %c) {
  %r = call float @llvm.fma.f32(float %a, float %b, float %c)
  ret float %r
}

; CHECK-LABEL: fms:
; CHECK: msub.f %d2, %d6, %d4, %d5
; CHECK-NEXT: ret
define float @fms(float %a, float %b, float %c) {
  %n = fneg float %a
  %r = call float @llvm.fmuladd.f32(float %n, float %b, float %c)
  ret float %r
}

; CHECK-LABEL: neg:
; CHECK: addih %d2, %d4, 32768
; CHECK-NEXT: ret
define float @neg(float %a) {
  %r = fneg float %a
  ret float %r
}
declare float @llvm.fabs.f32(float)
declare float @llvm.copysign.f32(float, float)

; CHECK-LABEL: abs:
; CHECK: insert %d2, %d4, 0, 31, 1
; CHECK-NEXT: ret
define float @abs(float %a) {
  %r = call float @llvm.fabs.f32(float %a)
  ret float %r
}

; CHECK-LABEL: cps:
; CHECK: ins.t %d2, %d4, 31, %d5, 31
; CHECK-NEXT: ret
define float @cps(float %a, float %b) {
  %r = call float @llvm.copysign.f32(float %a, float %b)
  ret float %r
}

; CHECK-LABEL: olt:
; CHECK: cmp.f %d0, %d4, %d5
; CHECK-NEXT: and %d2, %d0, 1
; CHECK-NEXT: ret
define i32 @olt(float %a, float %b) {
  %c = fcmp olt float %a, %b
  %r = zext i1 %c to i32
  ret i32 %r
}

; CHECK-LABEL: une:
; CHECK: cmp.f %d0, %d4, %d5
; CHECK-NEXT: and %d0, %d0, 13
; CHECK-NEXT: ne %d2, %d0, 0
; CHECK-NEXT: ret
define i32 @une(float %a, float %b) {
  %c = fcmp une float %a, %b
  %r = zext i1 %c to i32
  ret i32 %r
}

; CHECK-LABEL: sel:
; CHECK: cmp.f %d0, %d4, %d5
; CHECK-NEXT: and %d0, %d0, 4
; CHECK-NEXT: sel %d2, %d0, %d4, %d5
; CHECK-NEXT: ret
define float @sel(float %a, float %b) {
  %c = fcmp ogt float %a, %b
  %r = select i1 %c, float %a, float %b
  ret float %r
}

; CHECK-LABEL: br:
; CHECK: cmp.f %d0, %d4, %d5
; CHECK-NEXT: jnz.t %d0, 0, {{.LBB[0-9_]+}}
; CHECK: movh %d2, 16320
; CHECK-NEXT: ret
; CHECK: movh %d0, 16269
; CHECK-NEXT: addi %d2, %d0, -13107
; CHECK-NEXT: ret
define float @br(float %a, float %b) {
  %c = fcmp uge float %a, %b
  br i1 %c, label %x, label %y
x: ret float 1.5
y: ret float 0x3FF19999A0000000
}

; CHECK-LABEL: f2i:
; CHECK: ftoiz %d2, %d4
; CHECK-NEXT: ret
define i32 @f2i(float %a) {
  %r = fptosi float %a to i32
  ret i32 %r
}
declare i8 @llvm.fptosi.sat.i8.f32(float)

; CHECK-LABEL: f2c:
; CHECK: ftoiz %d0, %d4
; CHECK-NEXT: sat.b %d2, %d0
; CHECK-NEXT: ret
define i8 @f2c(float %a) {
  %r = call i8 @llvm.fptosi.sat.i8.f32(float %a)
  ret i8 %r
}

; CHECK-LABEL: u2f:
; CHECK: utof %d2, %d4
; CHECK-NEXT: ret
define float @u2f(i32 %a) {
  %r = uitofp i32 %a to float
  ret float %r
}

; CHECK-LABEL: ld:
; CHECK: ld.w %d0, [%a4]12
; CHECK-NEXT: add.f %d2, %d0, %d4
; CHECK-NEXT: st.w [%a4], %d2
; CHECK-NEXT: ret
define float @ld(ptr %p, float %x) {
  %q = getelementptr float, ptr %p, i32 3
  %v = load float, ptr %q
  %r = fadd float %v, %x
  store float %r, ptr %p
  ret float %r
}
declare float @llvm.sqrt.f32(float)

; CHECK-LABEL: rsq:
; CHECK: call sqrtf
; CHECK-NEXT: ret
define float @rsq(float %a) {
  %r = call float @llvm.sqrt.f32(float %a)
  ret float %r
}

; CHECK-LABEL: h:
; CHECK: ftohp %d2, %d4
; CHECK-NEXT: ret
define half @h(float %a) {
  %r = fptrunc float %a to half
  ret half %r
}

; CHECK-LABEL: d:
; CHECK: call __extendsfdf2
; CHECK-NEXT: ret
define double @d(float %a) {
  %r = fpext float %a to double
  ret double %r
}

; CHECK-LABEL: strict:
; CHECK: add.f %d0, %d4, %d5
; CHECK-NEXT: cmp.f %d1, %d0, %d5
; CHECK-NEXT: and %d1, %d1, 1
; CHECK-NEXT: sel %d2, %d1, %d0, %d5
; CHECK-NEXT: ret
define float @strict(float %a, float %b) strictfp {
  %r = call float @llvm.experimental.constrained.fadd.f32(float %a, float %b, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  %c = call i1 @llvm.experimental.constrained.fcmps.f32(float %r, float %b, metadata !"olt", metadata !"fpexcept.strict") strictfp
  %s = select i1 %c, float %r, float %b
  ret float %s
}

; CHECK-LABEL: nan:
; CHECK: cmp.f %d0, %d4, %d4
; CHECK-NEXT: and %d0, %d0, 8
; CHECK-NEXT: sh %d2, %d0, -3
; CHECK-NEXT: ret
define i1 @nan(float %a) {
  %r = call i1 @llvm.is.fpclass.f32(float %a, i32 3)
  ret i1 %r
}

; CHECK-LABEL: z:
; CHECK: mov %d0, 0
; CHECK-NEXT: cmp.f %d0, %d4, %d0
; CHECK-NEXT: and %d0, %d0, 2
; CHECK-NEXT: sh %d2, %d0, -1
; CHECK-NEXT: ret
define i1 @z(float %a) {
  %r = call i1 @llvm.is.fpclass.f32(float %a, i32 96)
  ret i1 %r
}
declare i32 @llvm.lrint.i32.f32(float)

; CHECK-LABEL: lrint:
; CHECK: ftoi %d2, %d4
; CHECK-NEXT: ret
define i32 @lrint(float %a) {
  %r = call i32 @llvm.lrint.i32.f32(float %a)
  ret i32 %r
}
