// The FPU is on by default. Its arithmetic has no denormals, but its comparison
// does, so the optimizer must not assume a mode for single precision.
// Reference: TC-EXT-004, TC-EXT-005.

// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 -c %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=HARD
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 -msoft-float \
// RUN:   -mhard-float -c %s 2>&1 | FileCheck %s --check-prefix=HARD
// HARD-NOT: "-fpu"
// HARD: "-fdenormal-fp-math-f32=dynamic,dynamic"
// HARD-NOT: "-fpu"

// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 -msoft-float \
// RUN:   -c %s 2>&1 | FileCheck %s --check-prefix=SOFT
// SOFT-NOT: "-fdenormal-fp-math-f32
// SOFT: "-target-feature" "-fpu"
// SOFT-NOT: "-fdenormal-fp-math-f32

// RUN: %clang --target=tricore-none-eabi -mcpu=tc375 -dM -E %s \
// RUN:   | FileCheck %s --check-prefix=MACRO
// RUN: %clang --target=tricore-none-eabi -mcpu=tc375 -msoft-float -dM -E %s \
// RUN:   | FileCheck %s --check-prefix=NOMACRO
// MACRO: #define __TRICORE_FPU__ 1
// NOMACRO-NOT: __TRICORE_FPU__
