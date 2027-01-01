; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Integer operations and constants.

; CHECK-LABEL: add:
; CHECK: add %d2, %d4, %d5
; CHECK-NEXT: ret
define i32 @add(i32 %a, i32 %b) {
  %r = add i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: c1:
; CHECK: movh %d0, 4660
; CHECK-NEXT: addi %d2, %d0, 22136
; CHECK-NEXT: ret
define i32 @c1() {
  ret i32 305419896
}

; CHECK-LABEL: c2:
; CHECK: movh %d0, 65535
; CHECK-NEXT: addi %d2, %d0, -4464
; CHECK-NEXT: ret
define i32 @c2() {
  ret i32 -70000
}

; CHECK-LABEL: c3:
; CHECK: mov.u %d2, 65535
; CHECK-NEXT: ret
define i32 @c3() {
  ret i32 65535
}

; CHECK-LABEL: c4:
; CHECK: movh %d2, 16
; CHECK-NEXT: ret
define i32 @c4() {
  ret i32 1048576
}

; CHECK-LABEL: add64:
; CHECK: addx %d2, %d4, %d6
; CHECK-NEXT: addc %d3, %d5, %d7
; CHECK-NEXT: ret
define i64 @add64(i64 %a, i64 %b) {
  %r = add i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: sub64:
; CHECK: subx %d2, %d4, %d6
; CHECK-NEXT: subc %d3, %d5, %d7
; CHECK-NEXT: ret
define i64 @sub64(i64 %a, i64 %b) {
  %r = sub i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: mul64:
; CHECK: mul.u %e2, %d4, %d6
; CHECK-NEXT: madd %d0, %d3, %d4, %d7
; CHECK-NEXT: madd %d0, %d0, %d5, %d6
; CHECK: mov %d3, %d0
; CHECK-NEXT: ret
define i64 @mul64(i64 %a, i64 %b) {
  %r = mul i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: div64:
; CHECK: call __divdi3
; CHECK-NEXT: ret
define i64 @div64(i64 %a, i64 %b) {
  %r = sdiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: divrem:
; CHECK: div %e0, %d4, %d5
; CHECK-NEXT: xor %d2, %d0, %d1
; CHECK-NEXT: ret
define i32 @divrem(i32 %a, i32 %b) {
  %q = sdiv i32 %a, %b
  %m = srem i32 %a, %b
  %r = xor i32 %q, %m
  ret i32 %r
}

; CHECK-LABEL: mulhu:
; CHECK: mul.u %e0, %d4, %d5
; CHECK-NEXT: mov %d2, %d1
; CHECK-NEXT: ret
define i32 @mulhu(i32 %a, i32 %b) {
  %x = zext i32 %a to i64
  %y = zext i32 %b to i64
  %z = mul i64 %x, %y
  %h = lshr i64 %z, 32
  %r = trunc i64 %h to i32
  ret i32 %r
}

; CHECK-LABEL: shifts:
; CHECK: rsub %d0, %d5, 0
; CHECK-NEXT: sh %d0, %d4, %d0
; CHECK-NEXT: sha %d0, -3
; CHECK-NEXT: sh %d2, %d0, %d5
; CHECK-NEXT: ret
define i32 @shifts(i32 %a, i32 %n) {
  %x = lshr i32 %a, %n
  %y = ashr i32 %x, 3
  %z = shl i32 %y, %n
  ret i32 %z
}

; CHECK-LABEL: shl64:
; CHECK: and %d0, %d6, 31
; CHECK-NEXT: dextr %d1, %d5, %d4, %d0
; CHECK-NEXT: sh %d0, %d4, %d0
; CHECK-NEXT: extr.u %d2, %d6, 5, 1
; CHECK-NEXT: sel %d3, %d2, %d0, %d1
; CHECK-NEXT: seln %d2, %d2, %d0, 0
; CHECK-NEXT: ret
define i64 @shl64(i64 %a, i64 %n) {
  %r = shl i64 %a, %n
  ret i64 %r
}

; CHECK-LABEL: bits:
; CHECK: extr.u %d0, %d4, 7, 12
; CHECK-NEXT: add %d1, %d0, -1
; CHECK-NEXT: andn %d0, %d1, %d0
; CHECK-NEXT: popcnt.w %d0, %d0
; CHECK-NEXT: popcnt.w %d1, %d4
; CHECK-NEXT: add %d0, %d1
; CHECK-NEXT: dextr %d2, %d0, %d4, 27
; CHECK-NEXT: ret
define i32 @bits(i32 %a) {
  %b = lshr i32 %a, 7
  %c = and i32 %b, 4095
  %d = call i32 @llvm.cttz.i32(i32 %c, i1 false)
  %e = call i32 @llvm.ctpop.i32(i32 %a)
  %f = add i32 %d, %e
  %h = call i32 @llvm.fshr.i32(i32 %f, i32 %a, i32 5)
  ret i32 %h
}

; CHECK-LABEL: sel:
; CHECK: lt.u %d0, %d5, %d4
; CHECK-NEXT: sel %d2, %d0, %d4, 9
; CHECK-NEXT: ret
define i32 @sel(i32 %a, i32 %b) {
  %c = icmp ugt i32 %a, %b
  %r = select i1 %c, i32 %a, i32 9
  ret i32 %r
}
