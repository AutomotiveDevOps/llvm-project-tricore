// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -emit-llvm -disable-llvm-passes %s -o - | FileCheck %s

// The calling convention of the TriCore EABI v2.9, section 2.2.3.
// Reference: TC-ABI-001 to TC-ABI-010.

typedef struct {} S0;
typedef struct { char a, b, c; } S3;
typedef struct { void *p; } SP;
typedef struct { float a, b; } S8;
typedef struct { int a, b, c; } S12;
typedef int V2 __attribute__((vector_size(8)));
typedef int V4 __attribute__((vector_size(16)));
typedef union { int i; void *p; } TU __attribute__((transparent_union));

// CHECK: define{{.*}} signext i8 @scalars(i8 noundef signext %{{.*}}, i16 noundef zeroext %{{.*}}, i64 noundef %{{.*}}, double noundef %{{.*}}, ptr noundef %{{.*}})
char scalars(char a, unsigned short b, long long c, double d, void *e) { return a; }

// A structure of up to 64 bits is in data registers, whatever its members are.
// CHECK: define{{.*}} void @small(i32 %{{.*}}, i32 %{{.*}}, i64 %{{.*}}, i64 noundef %{{.*}}, i64 noundef %{{.*}})
void small(S0 z, S3 a, SP b, S8 c, _Complex float d, V2 e) {}

// The callee gets the address of a larger one and copies it.
// CHECK: define{{.*}} void @large(ptr noundef byref(%struct.S12) align 4 %[[A:.*]], ptr noundef byref({ double, double }) align 4 %{{.*}}, ptr noundef byref(<4 x i32>) align {{[0-9]+}} %{{.*}})
// CHECK: call void @llvm.memcpy{{.*}}ptr align 4 %[[A]], i32 12
void large(S12 a, _Complex double b, V4 c) { a.a = 1; }

// CHECK: define{{.*}} i32 @return3()
S3 return3(void) { S3 s = {0}; return s; }
// CHECK: define{{.*}} i64 @return8()
S8 return8(void) { S8 s = {0}; return s; }
// CHECK: define{{.*}} void @return12(ptr dead_on_unwind noalias writable sret(%struct.S12) align 4 %{{.*}})
S12 return12(void) { S12 s = {0}; return s; }

// CHECK: define{{.*}} void @transparent(i32 %{{.*}})
void transparent(TU u) {}

// Every variable argument uses whole words, with no alignment of 64-bit values.
// CHECK-LABEL: define{{.*}} @varargs(
// CHECK: getelementptr inbounds i8, ptr %{{.*}}, i32 8
// CHECK: load i64, ptr %{{.*}}, align 4
// CHECK: getelementptr inbounds i8, ptr %{{.*}}, i32 4
// CHECK: load ptr, ptr %{{.*}}, align 4
// CHECK: call void @llvm.memcpy{{.*}}i32 12
long long varargs(int n, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, n);
  long long a = __builtin_va_arg(ap, long long);
  S12 b = __builtin_va_arg(ap, S12);
  __builtin_va_end(ap);
  return a + b.a;
}
