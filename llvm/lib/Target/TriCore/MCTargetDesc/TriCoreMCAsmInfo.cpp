//===-- TriCoreMCAsmInfo.cpp - TriCore asm properties ---------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreMCAsmInfo.h"
#include "TriCoreFixupKinds.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

static StringRef getSpecifierPrefix(unsigned Specifier) {
  switch (Specifier) {
  case TriCore::S_HI:
    return "hi:";
  case TriCore::S_LO:
    return "lo:";
  case TriCore::S_SM:
    return "sm:";
  }
  llvm_unreachable("unknown specifier");
}

TriCoreMCAsmInfo::TriCoreMCAsmInfo(const Triple &TT,
                                   const MCTargetOptions &Options)
    : MCAsmInfoELF(TT, Options) {
  CodePointerSize = 4;
  CalleeSaveStackSlotSize = 4;
  MinInstAlignment = 2;
  MaxInstLength = 4;
  CommentString = "#";
  AlignmentIsInBytes = false;
  InternalSymbolPrefix = ".L";
  Data16bitsDirective = "\t.short\t";
  Data32bitsDirective = "\t.word\t";
  Data64bitsDirective = nullptr;
  SupportsDebugInformation = true;

  SpecifierExprPrintFn = [](const MCAsmInfo &MAI, raw_ostream &OS,
                            const MCSpecifierExpr &Expr) {
    OS << getSpecifierPrefix(Expr.getSpecifier());
    MAI.printExpr(OS, *Expr.getSubExpr());
  };
}
