//===--- BuiltinsTriCore.td - TriCore builtins -------------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Each builtin is the intrinsic of the same name in IntrinsicsTriCore.td.
// clang/docs/TriCoreSupport.md describes them.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-EXT-008.
//
//===----------------------------------------------------------------------===//

include "clang/Basic/BuiltinsBase.td"

class TriCoreBuiltin<string prototype, list<Attribute> attributes = []>
    : TargetBuiltin {
  let Spellings = ["__builtin_tricore_" # NAME];
  let Attributes = !listconcat([NoThrow], attributes);
  let Prototype = prototype;
}

def mfcr : TriCoreBuiltin<"unsigned int(_Constant unsigned int)">;
def mtcr : TriCoreBuiltin<"void(_Constant unsigned int, unsigned int)">;
def dsync : TriCoreBuiltin<"void()">;
def isync : TriCoreBuiltin<"void()">;
def enable : TriCoreBuiltin<"void()">;
def disable : TriCoreBuiltin<"unsigned int()">;
def restore : TriCoreBuiltin<"void(unsigned int)">;
def debug : TriCoreBuiltin<"void()">;
def nop : TriCoreBuiltin<"void()">;
def wait : TriCoreBuiltin<"void()">;
def syscall : TriCoreBuiltin<"void(_Constant unsigned int)">;

def crc32_b : TriCoreBuiltin<"unsigned int(unsigned int, unsigned int)",
                             [Const]>;
def crc32b_w : TriCoreBuiltin<"unsigned int(unsigned int, unsigned int)",
                              [Const]>;
def crc32l_w : TriCoreBuiltin<"unsigned int(unsigned int, unsigned int)",
                              [Const]>;
def parity : TriCoreBuiltin<"unsigned int(unsigned int)", [Const]>;

// Floating-point flags and rounding mode.
def updfl : TriCoreBuiltin<"void(unsigned int)"> {
  let Features = "fpu";
}

// Atomic operations on the bits of a word that are set in the mask.
def ldmst
    : TriCoreBuiltin<"void(unsigned int volatile *, unsigned int, unsigned int)">;
def swapmsk_w
    : TriCoreBuiltin<"unsigned int(unsigned int volatile *, unsigned int, unsigned int)">;

class TriCoreDSPBuiltin<string prototype> : TriCoreBuiltin<prototype, [Const]>;
class TriCoreFPUBuiltin<string prototype> : TriCoreDSPBuiltin<prototype> {
  let Features = "fpu";
}

include "clang/Basic/BuiltinsTriCoreDSP.td"
