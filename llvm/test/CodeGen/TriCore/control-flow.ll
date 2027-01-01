; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; Branches, loops and jump tables.

@g = global i32 7

; CHECK-LABEL: loop:
; CHECK: mov %d2, 0
; CHECK-NEXT: jlez %d4, .LBB{{[0-9]+}}_3
; CHECK: mov.d %d0, %a4
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK: mov.a %a2, %d0
; CHECK-NEXT: ld.w %d1, [%a2]
; CHECK-NEXT: add %d2, %d1
; CHECK-NEXT: add %d0, 4
; CHECK-NEXT: add %d4, -1
; CHECK-NEXT: jnz %d4, .LBB{{[0-9]+}}_2
; CHECK-NEXT: .LBB{{[0-9]+}}_3:
; CHECK-NEXT: ret
define i32 @loop(ptr %p, i32 %n) {
entry:
  %c = icmp sgt i32 %n, 0
 br i1 %c, label %b, label %e
b:
  %i = phi i32 [0,%entry],[%j,%b]
  %s = phi i32 [0,%entry],[%t,%b]
  %q = getelementptr i32, ptr %p, i32 %i
  %v = load i32, ptr %q
  %t = add i32 %s, %v
  %j = add i32 %i, 1
  %d = icmp eq i32 %j, %n
 br i1 %d, label %e, label %b
e:
  %r = phi i32 [0,%entry],[%t,%b]
  ret i32 %r
}

; CHECK-LABEL: bt:
; CHECK: jnz.t %d4, 3, .LBB{{[0-9]+}}_2
; CHECK: mov %d0, 1
; CHECK-NEXT: movh.a %a2, hi:g
; CHECK-NEXT: st.w [%a2]lo:g, %d0
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: ret
define void @bt(i32 %a) {
  %b = and i32 %a, 8
  %c = icmp eq i32 %b, 0
 br i1 %c, label %x, label %y
x: store i32 1, ptr @g
  ret void
y: ret void
}

; CHECK-LABEL: sw:
; CHECK: jge.u %d4, 5, .LBB{{[0-9]+}}_7
; CHECK: movh.a %a2, hi:.LJTI{{[0-9]+}}_0
; CHECK-NEXT: lea %a2, [%a2]lo:.LJTI{{[0-9]+}}_0
; CHECK-NEXT: addsc.a %a2, %a2, %d4, 2
; CHECK-NEXT: ld.w %d0, [%a2]
; CHECK-NEXT: mov.a %a2, %d0
; CHECK-NEXT: ji %a2
; CHECK-NEXT: .LBB{{[0-9]+}}_2:
; CHECK-NEXT: mov %d2, 11
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_3:
; CHECK-NEXT: mov %d2, 1000
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_4:
; CHECK-NEXT: mov %d2, 5
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_5:
; CHECK-NEXT: mov %d2, 77
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_6:
; CHECK-NEXT: mov %d2, 22
; CHECK-NEXT: ret
; CHECK-NEXT: .LBB{{[0-9]+}}_7:
; CHECK-NEXT: mov %d2, 0
; CHECK-NEXT: ret
define i32 @sw(i32 %a) {
 switch i32 %a, label %d [ i32 0, label %x
 i32 1, label %y
 i32 2, label %z
 i32 3, label %w
 i32 4, label %v ]
x: ret i32 11
y: ret i32 22
z: ret i32 5
w: ret i32 77
v: ret i32 1000
d: ret i32 0
}
