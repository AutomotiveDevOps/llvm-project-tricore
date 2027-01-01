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
#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/Basic/DiagnosticSema.h"
#include "clang/Basic/TargetBuiltins.h"
#include "clang/Sema/Attr.h"
#include "clang/Sema/ParsedAttr.h"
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

// Nobody passes arguments to a handler or takes its result.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
// handlers"; TC-ABI-012.
bool SemaTriCore::checkHandler(const Decl *D, const ParsedAttr &AL,
                               bool AllowParameter) {
  if (const auto *MD = dyn_cast<CXXMethodDecl>(D); MD && MD->isInstance()) {
    Diag(AL.getLoc(), diag::err_tricore_handler_method) << AL;
    return false;
  }
  auto IsParameter = [&](QualType Ty) {
    return Ty->isDependentType() || (Ty->isIntegralOrEnumerationType() &&
                                     getASTContext().getTypeSize(Ty) <= 32);
  };
  QualType Result = getFunctionOrMethodResultType(D);
  bool IsValid = Result->isVoidType() || Result->isDependentType();
  // A declaration without a prototype says nothing about the parameters.
  if (hasFunctionProto(D)) {
    unsigned Count = getFunctionOrMethodNumParams(D);
    IsValid &= !isFunctionOrMethodVariadic(D) && Count <= AllowParameter &&
               (!Count || IsParameter(getFunctionOrMethodParamType(D, 0)));
  }
  if (!IsValid)
    Diag(D->getLocation(), diag::err_tricore_handler_signature)
        << AL << AllowParameter;
  return IsValid;
}

// Often only the code at the vector refers to a handler, so the compiler must
// keep it.
void SemaTriCore::handleInterruptHandlerAttr(Decl *D, const ParsedAttr &AL) {
  if (!checkHandler(D, AL, /*AllowParameter=*/true))
    return;
  D->addAttr(::new (getASTContext())
                 TriCoreInterruptHandlerAttr(getASTContext(), AL));
  D->addAttr(UsedAttr::CreateImplicit(getASTContext()));
}

void SemaTriCore::handleInterruptAttr(Decl *D, const ParsedAttr &AL) {
  int Priority = TriCoreInterruptAttr::DefaultPriority;
  if (AL.getNumArgs()) {
    uint32_t Value;
    const Expr *E = AL.getArgAsExpr(0);
    if (!SemaRef.checkUInt32Argument(AL, E, Value))
      return;
    if (Value > 255) {
      Diag(E->getBeginLoc(), diag::err_attribute_argument_out_of_range)
          << AL << 0 << 255 << E->getSourceRange();
      return;
    }
    Priority = Value;
  }
  if (!checkHandler(D, AL, /*AllowParameter=*/false))
    return;
  D->addAttr(::new (getASTContext())
                 TriCoreInterruptAttr(getASTContext(), AL, Priority));
  D->addAttr(UsedAttr::CreateImplicit(getASTContext()));
}

void SemaTriCore::handleTrapAttr(Decl *D, const ParsedAttr &AL) {
  if (!checkHandler(D, AL, /*AllowParameter=*/true))
    return;
  D->addAttr(::new (getASTContext()) TriCoreTrapAttr(getASTContext(), AL));
  D->addAttr(UsedAttr::CreateImplicit(getASTContext()));
}

} // namespace clang
