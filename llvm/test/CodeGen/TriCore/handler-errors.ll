; RUN: not llc -mtriple=tricore -mcpu=tc162p -filetype=null < %s 2>&1 | FileCheck %s

; Requirements: TC-ABI-012.

; CHECK: in function value {{.*}}: a handler must return void
define i32 @value() "interrupt"="save" {
  ret i32 0
}

; CHECK: in function argument {{.*}}: a handler must return void
define void @argument(i32 %x) "interrupt"="save" {
  ret void
}

; CHECK: in function wide {{.*}}: a handler must return void
define void @wide(i64 %x) "interrupt"="trap" {
  ret void
}

; CHECK: in function unknown {{.*}}: unknown value of the attribute "interrupt"
define void @unknown() "interrupt"="other" {
  ret void
}

; CHECK: in function priority {{.*}}: invalid interrupt priority
define void @priority() "interrupt"="save" "interrupt-priority"="256" {
  ret void
}

; CHECK: in function trap_priority {{.*}}: invalid interrupt priority
define void @trap_priority() "interrupt"="trap" "interrupt-priority"="1" {
  ret void
}
