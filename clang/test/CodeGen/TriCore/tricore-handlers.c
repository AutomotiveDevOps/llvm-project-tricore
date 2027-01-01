// RUN: %clang_cc1 -triple tricore -target-cpu tc162p -O1 -emit-llvm -o - %s | FileCheck %s

// Requirements: TC-ABI-012.

volatile int flag;

// Only the code at the vector refers to a handler, so it must stay.
// CHECK: @llvm.compiler.used = appending global {{.*}}@hidden

// CHECK: define{{.*}} void @illd() {{.*}}[[VECTOR:#[0-9]+]]
extern void __attribute__((interrupt_handler)) illd();
void illd(void) { flag = 1; }

// CHECK: define{{.*}} void @plain() {{.*}}[[SAVE:#[0-9]+]]
__attribute__((tricore_interrupt)) void plain(void) { flag = 1; }

// CHECK: define{{.*}} void @nested() {{.*}}[[NESTED:#[0-9]+]]
__attribute__((tricore_interrupt(20))) void nested(void) { flag = 1; }

// CHECK: define internal void @hidden(i32 {{.*}}) {{.*}}[[TRAP:#[0-9]+]]
__attribute__((tricore_trap)) static void hidden(unsigned tin) { flag = tin; }

// CHECK: define{{.*}} void @normal() {{.*}}[[NORMAL:#[0-9]+]]
void normal(void) { flag = 1; }

// CHECK-DAG: attributes [[VECTOR]] = {{{.*}}noinline{{.*}}"interrupt"="vector"
// CHECK-DAG: attributes [[SAVE]] = {{{.*}}noinline{{.*}}"interrupt"="save"
// CHECK-DAG: attributes [[NESTED]] = {{{.*}}noinline{{.*}}"interrupt"="save" "interrupt-priority"="20"
// CHECK-DAG: attributes [[TRAP]] = {{{.*}}noinline{{.*}}"interrupt"="trap"
// CHECK-NOT: attributes [[NORMAL]] = {{{.*}}"interrupt"
