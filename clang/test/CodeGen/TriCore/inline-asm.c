// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -emit-llvm %s -o - | FileCheck %s

// CHECK-LABEL: @operands(
// CHECK: call void asm sideeffect "st.w [$1]0, $0", "d,a,~{d15},~{memory}"(i32 %{{.*}}, ptr %{{.*}})
// CHECK: call void asm sideeffect "# $0 $1", "@3Ks4,d@3Ks9"(i32 -8, i32 %{{.*}})
void operands(int x, int *p) {
  __asm__ volatile("st.w [%1]0, %0" : : "d"(x), "a"(p) : "d15", "memory");
  __asm__ volatile("# %0 %1" : : "Ks4"(-8), "dKs9"(x));
}

// CHECK-LABEL: @bound(
// CHECK: call i32 asm "mov $0, $1", "={d9},{d4}"(i32 %{{.*}})
int bound(int x) {
  register int in __asm__("d4") = x;
  register int out __asm__("d9");
  __asm__("mov %0, %1" : "=d"(out) : "d"(in));
  return out;
}
