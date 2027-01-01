; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Multiply-add with a 64-bit sum, bit fields and saturation.
; Reference: TC-EXT-006.

; CHECK-LABEL: mac:
; CHECK: madd %e2, %e4, %d6, %d7
; CHECK-NEXT: ret
define i64 @mac(i64 %s, i32 %a, i32 %b) {
  %x = sext i32 %a to i64
  %y = sext i32 %b to i64
  %m = mul i64 %x, %y
  %r = add i64 %s, %m
  ret i64 %r
}

; CHECK-LABEL: msu:
; CHECK: msub.u %e2, %e4, %d6, %d7
; CHECK-NEXT: ret
define i64 @msu(i64 %s, i32 %a, i32 %b) {
  %x = zext i32 %a to i64
  %y = zext i32 %b to i64
  %m = mul i64 %x, %y
  %r = sub i64 %s, %m
  ret i64 %r
}

; CHECK-LABEL: ins:
; CHECK: insert %d2, %d4, %d5, 4, 8
; CHECK-NEXT: ret
define i32 @ins(i32 %a, i32 %b) {
  %k = and i32 %a, -4081
  %m = shl i32 %b, 4
  %n = and i32 %m, 4080
  %r = or i32 %k, %n
  ret i32 %r
}

; CHECK-LABEL: insc:
; CHECK: insert %d2, %d4, 5, 4, 8
; CHECK-NEXT: ret
define i32 @insc(i32 %a) {
  %k = and i32 %a, -4081
  %r = or i32 %k, 80
  ret i32 %r
}

; CHECK-LABEL: sx:
; CHECK: extr %d2, %d4, 11, 12
; CHECK-NEXT: ret
define i32 @sx(i32 %a) {
  %l = shl i32 %a, 9
  %r = ashr i32 %l, 20
  ret i32 %r
}
declare i32 @llvm.sadd.sat.i32(i32, i32)
declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.smin.i32(i32, i32)

; CHECK-LABEL: sat:
; CHECK: adds %d0, %d4, %d5
; CHECK-NEXT: sat.b %d2, %d0
; CHECK-NEXT: ret
define i32 @sat(i32 %a, i32 %b) {
  %s = call i32 @llvm.sadd.sat.i32(i32 %a, i32 %b)
  %t = call i32 @llvm.smax.i32(i32 %s, i32 -128)
  %u = call i32 @llvm.smin.i32(i32 %t, i32 127)
  ret i32 %u
}
