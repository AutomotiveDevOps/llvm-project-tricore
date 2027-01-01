//===----- SemaTriCore.cpp -- TriCore target-specific routines ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-EXT-007.
//
//===----------------------------------------------------------------------===//

#include "clang/Sema/SemaTriCore.h"
#include "clang/Basic/TargetBuiltins.h"
#include "clang/Sema/Sema.h"

namespace clang {

SemaTriCore::SemaTriCore(Sema &S) : SemaBase(S) {}

bool SemaTriCore::CheckTriCoreBuiltinFunctionCall(unsigned BuiltinID,
                                                  CallExpr *TheCall) {
  switch (BuiltinID) {
  default: {
    // The other constants are the last parameter of a DSP builtin: a shift of 0
    // or 1, and the control value of SHUFFLE. 'I' marks a constant.
    StringRef Type = getASTContext().BuiltinInfo.getTypeString(BuiltinID);
    if (!Type.ends_with("Ii"))
      return false;
    int Max = BuiltinID == TriCore::BI__builtin_tricore_shuffle ? 511 : 1;
    return SemaRef.BuiltinConstantArgRange(TheCall, TheCall->getNumArgs() - 1,
                                           0, Max);
  }
  case TriCore::BI__builtin_tricore_mfcr:
  case TriCore::BI__builtin_tricore_mtcr:
    // A word-aligned 16-bit address.
    return SemaRef.BuiltinConstantArgRange(TheCall, 0, 0, 0xfffc) ||
           SemaRef.BuiltinConstantArgMultiple(TheCall, 0, 4);
  case TriCore::BI__builtin_tricore_syscall:
    // The trap identification number has 8 bits.
    return SemaRef.BuiltinConstantArgRange(TheCall, 0, 0, 255);
  }
}

} // namespace clang
