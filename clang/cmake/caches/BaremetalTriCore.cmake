# Build the compiler-rt builtins for bare-metal TriCore (cross-compiling)
#
# Use this as:
#
#  $ cmake -GNinja -DCMAKE_BUILD_TYPE=Release \
#    -DLLVM_ENABLE_PROJECTS="clang;lld" \
#    -C../clang/cmake/caches/BaremetalTriCore.cmake ../llvm
#  $ ninja builtins-tricore-unknown-none-eabi
#
# The library goes into the resource directory of Clang, where the driver finds
# it. Every supported chip has the TC1.6.2P core, so one library is enough.
#
# Reference: plans/20270101_020043_tricore-llvm-backend.md, "compiler-rt
# builtins"; TC-RT-002.
#
set(TRIPLE tricore-unknown-none-eabi)
set(LLVM_BUILTIN_TARGETS ${TRIPLE} CACHE STRING "")

set(BUILTINS_${TRIPLE}_CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "")
set(BUILTINS_${TRIPLE}_CMAKE_SYSTEM_NAME Generic CACHE STRING "")
set(BUILTINS_${TRIPLE}_COMPILER_RT_BAREMETAL_BUILD ON CACHE BOOL "")
# The target has no position-independent code.
set(BUILTINS_${TRIPLE}_COMPILER_RT_BUILTINS_ENABLE_PIC OFF CACHE BOOL "")
# There is no default core, and no C library to build against.
foreach(lang C CXX ASM)
  set(BUILTINS_${TRIPLE}_CMAKE_${lang}_FLAGS "-mcpu=tc162p -ffreestanding"
      CACHE STRING "")
endforeach()
