//===--- TriCore.cpp - Implement TriCore target feature support -----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements TriCore TargetInfo objects.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins";
// TC-SEL-008, TC-SEL-009, TC-SEL-012, TC-IR-008.
//
//===----------------------------------------------------------------------===//

#include "TriCore.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/MacroBuilder.h"
#include "clang/Basic/TargetBuiltins.h"
#include "llvm/TargetParser/TriCoreTargetParser.h"

using namespace clang;
using namespace clang::targets;

static constexpr int NumBuiltins =
    TriCore::LastTSBuiltin - Builtin::FirstTSBuiltin;

#define GET_BUILTIN_STR_TABLE
#include "clang/Basic/BuiltinsTriCore.inc"
#undef GET_BUILTIN_STR_TABLE

static constexpr Builtin::Info BuiltinInfos[] = {
#define GET_BUILTIN_INFOS
#include "clang/Basic/BuiltinsTriCore.inc"
#undef GET_BUILTIN_INFOS
};
static_assert(std::size(BuiltinInfos) == NumBuiltins);

llvm::SmallVector<Builtin::InfosShard>
TriCoreTargetInfo::getTargetBuiltins() const {
  return {{&BuiltinStrings, BuiltinInfos}};
}

bool TriCoreTargetInfo::isValidCPUName(StringRef Name) const {
  return !llvm::TriCore::resolveCPU(Name).empty();
}

void TriCoreTargetInfo::fillValidCPUList(
    SmallVectorImpl<StringRef> &Values) const {
  llvm::TriCore::fillValidCPUList(Values);
}

bool TriCoreTargetInfo::setCPU(StringRef Name) {
  CPU = Name.str();
  return isValidCPUName(Name);
}

bool TriCoreTargetInfo::initFeatureMap(
    llvm::StringMap<bool> &Features, DiagnosticsEngine &Diags, StringRef CPU,
    const std::vector<std::string> &FeatureVec) const {
  // Every core has the single-precision FPU.
  if (isValidCPUName(CPU))
    Features["fpu"] = true;
  return TargetInfo::initFeatureMap(Features, Diags, CPU, FeatureVec);
}

bool TriCoreTargetInfo::handleTargetFeatures(std::vector<std::string> &Features,
                                             DiagnosticsEngine &Diags) {
  for (StringRef Feature : Features)
    if (Feature.drop_front() == "fpu")
      HasFPU = Feature.front() == '+';
  return true;
}

void TriCoreTargetInfo::getTargetDefines(const LangOptions &Opts,
                                         MacroBuilder &Builder) const {
  Builder.defineMacro("__tricore__");
  Builder.defineMacro("__tricore");
  Builder.defineMacro("__TRICORE__");
  if (HasFPU)
    Builder.defineMacro("__TRICORE_FPU__");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_2");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4");

  // The architecture, the core, and the chip or the family if one was named:
  // __TC162__, __TC162P__ and __TC375__.
  StringRef Core = llvm::TriCore::resolveCPU(CPU);
  if (Core.empty())
    return;
  StringRef Arch =
      llvm::TriCore::getArchName(llvm::TriCore::getCPUArch(Core));
  Builder.defineMacro("__" + Arch.upper() + "__");
  Builder.defineMacro("__" + Core.upper() + "__");
  if (CPU != Core)
    Builder.defineMacro("__" + StringRef(CPU).upper() + "__");
}

static const char *const GCCRegNames[] = {
    "d0",  "d1",  "d2",  "d3",  "d4",  "d5",  "d6",  "d7",  "d8",  "d9",
    "d10", "d11", "d12", "d13", "d14", "d15", "a0",  "a1",  "a2",  "a3",
    "a4",  "a5",  "a6",  "a7",  "a8",  "a9",  "a10", "a11", "a12", "a13",
    "a14", "a15", "e0",  "e2",  "e4",  "e6",  "e8",  "e10", "e12", "e14",
    "p0",  "p2",  "p4",  "p6",  "p8",  "p10", "p12", "p14", "psw"};

ArrayRef<const char *> TriCoreTargetInfo::getGCCRegNames() const {
  return llvm::ArrayRef(GCCRegNames);
}

ArrayRef<TargetInfo::GCCRegAlias> TriCoreTargetInfo::getGCCRegAliases() const {
  static const TargetInfo::GCCRegAlias Aliases[] = {{{"sp"}, "a10"},
                                                    {{"ra"}, "a11"}};
  return llvm::ArrayRef(Aliases);
}

// An immediate constraint is 'K', 's' or 'u', and the width in bits as a digit
// in base 36: Ks4, Ks9, Ksg, Ku4 and so on. The GNU toolchain has the same
// names.
static bool parseImmediate(const char *Name, bool &Signed, unsigned &Width) {
  if (Name[0] != 'K' || (Name[1] != 's' && Name[1] != 'u'))
    return false;
  Signed = Name[1] == 's';
  return !StringRef(Name + 2).take_front(1).getAsInteger(36, Width) &&
         Width >= 1 && Width <= 16;
}

bool TriCoreTargetInfo::validateAsmConstraint(
    const char *&Name, TargetInfo::ConstraintInfo &Info) const {
  switch (*Name) {
  case 'd': // A data register.
  case 'a': // An address register.
    Info.setAllowsRegister();
    return true;
  }

  bool Signed;
  unsigned Width;
  if (!parseImmediate(Name, Signed, Width))
    return false;
  if (Signed)
    Info.setRequiresImmediate(-(1 << (Width - 1)), (1 << (Width - 1)) - 1);
  else
    Info.setRequiresImmediate(0, (1 << Width) - 1);
  Name += 2;
  return true;
}

std::string
TriCoreTargetInfo::convertConstraint(const char *&Constraint) const {
  bool Signed;
  unsigned Width;
  if (!parseImmediate(Constraint, Signed, Width))
    return TargetInfo::convertConstraint(Constraint);
  std::string Result = "@3" + std::string(Constraint, 3);
  Constraint += 2;
  return Result;
}

// A data register has 32 bits, and a pair of them has 64. There is no operand
// for a pair of address registers.
static bool fitsRegister(StringRef Constraint, unsigned Size) {
  if (Size <= 32 || Constraint.find_first_of("mog") != StringRef::npos)
    return true;
  if (Constraint.find_first_of("rd") != StringRef::npos)
    return Size <= 64;
  return !Constraint.contains('a');
}

bool TriCoreTargetInfo::validateOutputSize(
    const llvm::StringMap<bool> &FeatureMap, StringRef Constraint,
    unsigned Size) const {
  return fitsRegister(Constraint, Size);
}

bool TriCoreTargetInfo::validateInputSize(
    const llvm::StringMap<bool> &FeatureMap, StringRef Constraint,
    unsigned Size) const {
  return fitsRegister(Constraint, Size);
}
