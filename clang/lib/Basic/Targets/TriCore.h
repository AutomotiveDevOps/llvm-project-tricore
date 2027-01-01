//===--- TriCore.h - Declare TriCore target feature support -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares TriCore TargetInfo objects.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins";
// TriCore EABI v2.9, 2.1; TC-SEL-004 to TC-SEL-013, TC-IR-001.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_BASIC_TARGETS_TRICORE_H
#define LLVM_CLANG_LIB_BASIC_TARGETS_TRICORE_H

#include "clang/Basic/TargetInfo.h"
#include "clang/Basic/TargetOptions.h"
#include "llvm/Support/Compiler.h"
#include "llvm/TargetParser/Triple.h"

namespace clang {
namespace targets {

class LLVM_LIBRARY_VISIBILITY TriCoreTargetInfo : public TargetInfo {
  // The name from the command line: a core, a chip or a chip family.
  std::string CPU;
  bool HasFPU = false;

public:
  TriCoreTargetInfo(const llvm::Triple &Triple, const TargetOptions &)
      : TargetInfo(Triple) {
    NoAsmVariants = true;
    TLSSupported = false;
    // 64-bit types have word alignment.
    LongLongAlign = 32;
    DoubleAlign = LongDoubleAlign = 32;
    SuitableAlign = 32;
    DefaultAlignForAttributeAligned = 32;
    // The EABI does not give these types. They are the types of the GNU
    // toolchain, so that C++ names match.
    SizeType = UnsignedLong;
    PtrDiffType = SignedLong;
    IntPtrType = SignedLong;
    WCharType = SignedInt;
    WIntType = UnsignedInt;
    // EABI 2.1.1, 2.1.4.2 and 2.1.4.3.
    ShortEnumsFitSigned = true;
    MinMultiByteRecordAlign = 16;
    UseBitFieldWidthAlignment = true;
    // CMPSWAP.W works on words. Interrupts and other cores do not see a part
    // of an aligned word.
    MaxAtomicPromoteWidth = MaxAtomicInlineWidth = 32;
    HasStrictFP = true;
    resetDataLayout();
  }

  void getTargetDefines(const LangOptions &Opts,
                        MacroBuilder &Builder) const override;
  llvm::SmallVector<Builtin::InfosShard> getTargetBuiltins() const override;

  bool hasFeature(StringRef Feature) const override {
    return Feature == "tricore" || (Feature == "fpu" && HasFPU);
  }
  bool initFeatureMap(llvm::StringMap<bool> &Features, DiagnosticsEngine &Diags,
                      StringRef CPU,
                      const std::vector<std::string> &FeatureVec) const override;
  bool handleTargetFeatures(std::vector<std::string> &Features,
                            DiagnosticsEngine &Diags) override;

  // The features of a target attribute.
  bool isValidFeatureName(StringRef Feature) const override {
    return Feature == "fpu";
  }

  bool isValidCPUName(StringRef Name) const override;
  void fillValidCPUList(SmallVectorImpl<StringRef> &Values) const override;
  bool setCPU(StringRef Name) override;

  StringRef getABI() const override { return "eabi"; }
  bool setABI(const std::string &Name) override { return Name == "eabi"; }

  ArrayRef<const char *> getGCCRegNames() const override;
  ArrayRef<TargetInfo::GCCRegAlias> getGCCRegAliases() const override;
  bool validateAsmConstraint(const char *&Name,
                             TargetInfo::ConstraintInfo &Info) const override;
  std::string convertConstraint(const char *&Constraint) const override;
  bool validateOutputSize(const llvm::StringMap<bool> &FeatureMap,
                          StringRef Constraint, unsigned Size) const override;
  bool validateInputSize(const llvm::StringMap<bool> &FeatureMap,
                         StringRef Constraint, unsigned Size) const override;
  std::string_view getClobbers() const override { return ""; }

  BuiltinVaListKind getBuiltinVaListKind() const override {
    return TargetInfo::VoidPtrBuiltinVaList;
  }

  bool allowsLargerPreferedTypeAlignment() const override { return false; }
  bool hasBitIntType() const override { return true; }
};

} // namespace targets
} // namespace clang

#endif // LLVM_CLANG_LIB_BASIC_TARGETS_TRICORE_H
