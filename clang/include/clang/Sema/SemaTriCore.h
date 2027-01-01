//===----- SemaTriCore.h -- TriCore target-specific routines --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
// \file
// This file declares semantic analysis functions specific to TriCore.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-EXT-007.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_SEMA_SEMATRICORE_H
#define LLVM_CLANG_SEMA_SEMATRICORE_H

#include "clang/AST/ASTFwd.h"
#include "clang/Sema/SemaBase.h"

namespace clang {

class ParsedAttr;

class SemaTriCore : public SemaBase {
public:
  SemaTriCore(Sema &S);

  bool CheckTriCoreBuiltinFunctionCall(unsigned BuiltinID, CallExpr *TheCall);

  void handleInterruptHandlerAttr(Decl *D, const ParsedAttr &AL);
  void handleInterruptAttr(Decl *D, const ParsedAttr &AL);
  void handleTrapAttr(Decl *D, const ParsedAttr &AL);

private:
  bool checkHandler(const Decl *D, const ParsedAttr &AL, bool AllowParameter);
};

} // namespace clang

#endif // LLVM_CLANG_SEMA_SEMATRICORE_H
