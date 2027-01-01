//===- TriCoreTargetParser.cpp - Parser for TriCore names -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/TargetParser/TriCoreTargetParser.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

TriCore::ArchKind TriCore::parseArch(StringRef Arch) {
  return StringSwitch<ArchKind>(Arch)
#define TRICORE_ARCH(NAME, ENUM) .Case(NAME, ArchKind::ENUM)
#include "llvm/TargetParser/TriCoreTargetParser.def"
      .Default(ArchKind::Invalid);
}

StringRef TriCore::getArchName(ArchKind Arch) {
  switch (Arch) {
  case ArchKind::Invalid:
    return "";
#define TRICORE_ARCH(NAME, ENUM)                                               \
  case ArchKind::ENUM:                                                         \
    return NAME;
#include "llvm/TargetParser/TriCoreTargetParser.def"
  }
  llvm_unreachable("Unknown TriCore architecture");
}

StringRef TriCore::resolveCPU(StringRef Name) {
  return StringSwitch<StringRef>(Name)
#define TRICORE_CPU(NAME, ARCH) .Case(NAME, NAME)
#define TRICORE_ALIAS(NAME, CPU, KIND) .Case(NAME, CPU)
#include "llvm/TargetParser/TriCoreTargetParser.def"
      .Default("");
}

TriCore::ArchKind TriCore::getCPUArch(StringRef Name) {
  return StringSwitch<ArchKind>(resolveCPU(Name))
#define TRICORE_CPU(NAME, ARCH) .Case(NAME, ArchKind::ARCH)
#include "llvm/TargetParser/TriCoreTargetParser.def"
      .Default(ArchKind::Invalid);
}

bool TriCore::isChip(StringRef Name) {
  enum AliasKind { None, Chip, Family };
  return StringSwitch<AliasKind>(Name)
#define TRICORE_ALIAS(NAME, CPU, KIND) .Case(NAME, KIND)
#include "llvm/TargetParser/TriCoreTargetParser.def"
             .Default(None) == Chip;
}

void TriCore::fillValidArchList(SmallVectorImpl<StringRef> &Values) {
#define TRICORE_ARCH(NAME, ENUM) Values.push_back(NAME);
#include "llvm/TargetParser/TriCoreTargetParser.def"
}

void TriCore::fillValidCPUList(SmallVectorImpl<StringRef> &Values) {
#define TRICORE_CPU(NAME, ARCH) Values.push_back(NAME);
#define TRICORE_ALIAS(NAME, CPU, KIND) Values.push_back(NAME);
#include "llvm/TargetParser/TriCoreTargetParser.def"
}
