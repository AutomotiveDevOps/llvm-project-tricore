//===- IntrinsicsTriCore.td - TriCore intrinsics -----------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-EXT-007, TC-EXT-013;
// TriCore architecture manual volume 2, V1.2.2, chapter 3.
//
//===----------------------------------------------------------------------===//

let TargetPrefix = "tricore" in {

// System operations. They have no memory attribute, so they also keep their
// place between memory accesses.
class TriCoreSystem<list<LLVMType> results, list<LLVMType> params,
                    list<IntrinsicProperty> props = []>
    : Intrinsic<results, params,
                !listconcat([IntrHasSideEffects, IntrWillReturn], props)>,
      ClangBuiltin<"__builtin_" # !substr(NAME, 4)>;

// Core special function registers. The address is a multiple of 4.
def int_tricore_mfcr : TriCoreSystem<[llvm_i32_ty], [llvm_i32_ty],
                                     [ImmArg<ArgIndex<0>>]>;
def int_tricore_mtcr : TriCoreSystem<[], [llvm_i32_ty, llvm_i32_ty],
                                     [ImmArg<ArgIndex<0>>]>;

def int_tricore_dsync : TriCoreSystem<[], []>;
def int_tricore_isync : TriCoreSystem<[], []>;

// Interrupt enable bit. "disable" returns the previous state.
def int_tricore_enable : TriCoreSystem<[], []>;
def int_tricore_disable : TriCoreSystem<[llvm_i32_ty], []>;
def int_tricore_restore : TriCoreSystem<[], [llvm_i32_ty]>;

def int_tricore_debug : TriCoreSystem<[], []>;
def int_tricore_nop : TriCoreSystem<[], []>;
def int_tricore_wait : TriCoreSystem<[], []>;
def int_tricore_syscall : TriCoreSystem<[], [llvm_i32_ty],
                                        [ImmArg<ArgIndex<0>>]>;

// Floating-point flags and rounding mode. Bits 15 to 8 select the bits of PSW
// that the instruction writes, and bits 7 to 0 are their values.
def int_tricore_updfl : TriCoreSystem<[], [llvm_i32_ty]>;

// Atomic operations on a word, for peripherals and semaphores. They write the
// bits of the value that are set in the mask. They have the effects of a
// volatile access. "swapmsk_w" returns the previous word.
def int_tricore_ldmst
    : TriCoreSystem<[], [llvm_ptr_ty, llvm_i32_ty, llvm_i32_ty]>;
def int_tricore_swapmsk_w
    : TriCoreSystem<[llvm_i32_ty], [llvm_ptr_ty, llvm_i32_ty, llvm_i32_ty]>;

// Operations without side effects.
class TriCorePure<list<LLVMType> params>
    : DefaultAttrsIntrinsic<[llvm_i32_ty], params,
                            [IntrNoMem, IntrSpeculatable]>,
      ClangBuiltin<"__builtin_" # !substr(NAME, 4)>;

// The first operand is the previous CRC, and the second one is the data.
def int_tricore_crc32_b : TriCorePure<[llvm_i32_ty, llvm_i32_ty]>;
def int_tricore_crc32b_w : TriCorePure<[llvm_i32_ty, llvm_i32_ty]>;
def int_tricore_crc32l_w : TriCorePure<[llvm_i32_ty, llvm_i32_ty]>;
def int_tricore_parity : TriCorePure<[llvm_i32_ty]>;

// Operations on packed values, fractions and saturating values. Each one is the
// instruction of the same name. PSW also gets overflow flags, which the program
// does not see.
class TriCoreDSP<LLVMType result, list<LLVMType> params,
                 list<IntrinsicProperty> props = []>
    : DefaultAttrsIntrinsic<[result], params,
                            !listconcat([IntrNoMem, IntrSpeculatable], props)>,
      ClangBuiltin<"__builtin_" # !substr(NAME, 4)>;

include "llvm/IR/IntrinsicsTriCoreDSP.td"

} // TargetPrefix = "tricore"
