// REQUIRES: tricore-registered-target
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -ffunction-sections -fdata-sections -emit-obj -O1 %s -o %t.o
// RUN: llvm-readelf -SW -s %t.o | FileCheck %s
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -emit-llvm -O1 %s -o - | FileCheck %s --check-prefix=IR

// "#pragma section" as in GCC for TriCore.
// Reference: plans/20270101_214109_tricore-firmware-fixes.md, "Section pragma".

#pragma section ".start" x
void start(void) {}
int beside_code = 1;
#pragma section
void after(void) {}

// One writable section for variables and constants.
#pragma section ".mixed" aw
const int mixed_constant = 3;
int mixed_data = 1;
int mixed_zero;
int *mixed_static(void) { static int counter = 7; return &counter; }
#pragma section

#pragma section ".noflags"
const int noflags_constant = 5;
#pragma section

#pragma section ".header" a
const int header = 0x1234;
#pragma section

#pragma section ".zero" awB
int zero;
#pragma section

// Code and data at the same time. The last one ends first.
#pragma section ".code2" ax
#pragma section ".const2" a
void code2(void) {}
const int const2 = 9;
#pragma section
void code2b(void) {}
const int outside = 9;
#pragma section

#pragma section ".unused" ax
__attribute__((section(".own"))) void own(void) {}
#pragma section
#pragma section

// CHECK-DAG: ] .start PROGBITS {{.*}} AX
// CHECK-DAG: ] .data.beside_code PROGBITS {{.*}} WA
// CHECK-DAG: ] .text.after PROGBITS {{.*}} AX
// CHECK-DAG: ] .mixed PROGBITS {{.*}} 000010 00 WA
// CHECK-DAG: ] .noflags PROGBITS {{.*}} WA
// CHECK-DAG: ] .header PROGBITS {{.*}} A
// CHECK-DAG: ] .zero NOBITS {{.*}} WA
// CHECK-DAG: ] .code2 PROGBITS {{.*}} AX
// CHECK-DAG: ] .const2 PROGBITS {{.*}} A
// CHECK-DAG: ] .rodata.outside
// CHECK-DAG: ] .own PROGBITS {{.*}} AX
// CHECK-NOT: ] .unused

// IR-DAG: define {{.*}}void @start(){{.*}} section ".start"
// IR-DAG: define {{.*}}void @code2b(){{.*}} section ".code2"
// IR-DAG: define {{.*}}void @own(){{.*}} section ".own"
