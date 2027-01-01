/// Selection of the TriCore architecture, core, tuning and ABI.
/// Reference: TC-SEL-003 to TC-SEL-009, TC-SEL-013, TC-NAME-003 to TC-NAME-010.

// RUN: %clang -### --target=tricore-none-eabi -march=tc162 -c %s 2>&1 | FileCheck %s --check-prefix=CORE
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc162p -c %s 2>&1 | FileCheck %s --check-prefix=CORE
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc162p -march=tc162 -mabi=eabi -c %s 2>&1 | FileCheck %s --check-prefix=CORE
// CORE: "-target-cpu" "tc162p"
// CORE-NOT: "-tune-cpu"
// CORE-SAME: "-target-abi" "eabi"

// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc334 -c %s 2>&1 | FileCheck %s --check-prefix=CHIP -DCHIP=tc334
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 -march=tc162 -c %s 2>&1 | FileCheck %s --check-prefix=CHIP -DCHIP=tc375
// RUN: %clang -### --target=tricore-none-eabi -march=tc162 -mcpu=tc37x -c %s 2>&1 | FileCheck %s --check-prefix=CHIP -DCHIP=tc37x
// CHIP: "-target-cpu" "[[CHIP]]"

// RUN: %clang -### --target=tricore-none-eabi -march=tc162 -mtune=tc162p -c %s 2>&1 | FileCheck %s --check-prefix=TUNE
// TUNE: "-target-cpu" "tc162p"
// TUNE-SAME: "-tune-cpu" "tc162p"

/// The assembler gets the same CPU, and it has no tuning.
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 -mtune=tc162p -c -x assembler %s 2>&1 | FileCheck %s --check-prefix=AS
// AS: "-cc1as"
// AS-SAME: "-target-cpu" "tc375"
// AS-NOT: "-tune-cpu"

// RUN: not %clang -### --target=tricore-none-eabi -c %s 2>&1 | FileCheck %s --check-prefix=NONE
// RUN: not %clang -### --target=tricore-none-eabi -c -x assembler %s 2>&1 | FileCheck %s --check-prefix=NONE
// RUN: not %clang -### --target=tricore-none-eabi -mtune=tc162p -c %s 2>&1 | FileCheck %s --check-prefix=NONE
// NONE: error: no TriCore CPU selected; use '-mcpu=' or '-march='

// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc3xx -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mcpu= -DVAL=tc3xx
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc999 -c -x assembler %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mcpu= -DVAL=tc999
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc162 -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mcpu= -DVAL=tc162
// RUN: not %clang -### --target=tricore-none-eabi -march=tc161 -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-march= -DVAL=tc161
// RUN: not %clang -### --target=tricore-none-eabi -march=tc18 -mcpu=tc375 -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-march= -DVAL=tc18
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc375 -march=tc162p -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-march= -DVAL=tc162p
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc375 -mtune=tc18 -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mtune= -DVAL=tc18
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc375 -mabi=stack -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mabi= -DVAL=stack
// RUN: not %clang -### --target=tricore-none-eabi -mcpu=tc375 -mabi=stack -mabi=eabi -c %s 2>&1 | FileCheck %s --check-prefix=BAD -DOPT=-mabi= -DVAL=stack
// BAD: error: unsupported argument '[[VAL]]' to option '[[OPT]]'

/// The list has the core, the chips and the families.
// RUN: %clang --target=tricore-none-eabi --print-supported-cpus 2>&1 | FileCheck %s --check-prefix=LIST
// RUN: %clang --target=tricore-none-eabi -mcpu=help 2>&1 | FileCheck %s --check-prefix=LIST
// LIST: Available CPUs for this target:
// LIST-DAG: tc162p
// LIST-DAG: tc375
// LIST-DAG: tc37x
