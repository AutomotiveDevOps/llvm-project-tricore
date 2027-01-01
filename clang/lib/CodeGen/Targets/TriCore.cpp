//===- TriCore.cpp --------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The register model of the TriCore EABI.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins";
// TriCore EABI v2.9, 2.2.3 to 2.2.5; TC-ABI-003 to TC-ABI-006.
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"
#include "llvm/ADT/StringExtras.h"

using namespace clang;
using namespace clang::CodeGen;

namespace {

class TriCoreABIInfo : public DefaultABIInfo {
public:
  TriCoreABIInfo(CodeGenTypes &CGT) : DefaultABIInfo(CGT) {}

  void computeInfo(CGFunctionInfo &FI) const override {
    if (!getCXXABI().classifyReturnType(FI))
      FI.getReturnInfo() = classifyReturnType(FI.getReturnType());
    for (auto &Arg : FI.arguments())
      Arg.info = classifyArgumentType(Arg.type);
  }

  RValue EmitVAArg(CodeGenFunction &CGF, Address VAListAddr, QualType Ty,
                   AggValueSlot Slot) const override;

private:
  ABIArgInfo classifySmall(QualType Ty) const;
  ABIArgInfo classifyReturnType(QualType Ty) const;
  ABIArgInfo classifyArgumentType(QualType Ty) const;
};

class TriCoreTargetCodeGenInfo : public TargetCodeGenInfo {
public:
  TriCoreTargetCodeGenInfo(CodeGenTypes &CGT)
      : TargetCodeGenInfo(std::make_unique<TriCoreABIInfo>(CGT)) {}

  void setTargetAttributes(const Decl *D, llvm::GlobalValue *GV,
                           CodeGenModule &CGM) const override;
};

} // namespace

// Classify a value of up to 64 bits. Structures, unions and other values that
// are not scalar are in data registers, whatever their members are.
ABIArgInfo TriCoreABIInfo::classifySmall(QualType Ty) const {
  uint64_t Size = getContext().getTypeSize(Ty);
  if (isAggregateTypeForABI(Ty) || Ty->isVectorType()) {
    if (!Size)
      return ABIArgInfo::getIgnore();
    return ABIArgInfo::getDirect(
        llvm::IntegerType::get(getVMContext(), Size <= 32 ? 32 : 64));
  }
  if (const auto *ED = Ty->getAsEnumDecl())
    Ty = ED->getIntegerType();
  return isPromotableIntegerTypeForABI(Ty) ? ABIArgInfo::getExtend(Ty)
                                           : ABIArgInfo::getDirect();
}

ABIArgInfo TriCoreABIInfo::classifyReturnType(QualType Ty) const {
  if (Ty->isVoidType())
    return ABIArgInfo::getIgnore();
  if (getContext().getTypeSize(Ty) > 64)
    return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace());
  return classifySmall(Ty);
}

ABIArgInfo TriCoreABIInfo::classifyArgumentType(QualType Ty) const {
  Ty = useFirstFieldIfTransparentUnion(Ty);
  if (CGCXXABI::RecordArgABI RAA = getRecordArgABI(Ty, getCXXABI()))
    return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace(),
                                   RAA == CGCXXABI::RAA_DirectInMemory);

  // The argument is the address of the object itself. The caller does not copy
  // it, so the callee copies it before any change.
  if (getContext().getTypeSize(Ty) > 64)
    return ABIArgInfo::getIndirectAliased(
        getContext().getTypeAlignInChars(Ty),
        getDataLayout().getAllocaAddrSpace());
  return classifySmall(Ty);
}

// Every variable argument is on the stack in the form that a register would
// have, and 64-bit values have word alignment.
RValue TriCoreABIInfo::EmitVAArg(CodeGenFunction &CGF, Address VAListAddr,
                                 QualType Ty, AggValueSlot Slot) const {
  ABIArgInfo Info = classifyArgumentType(Ty);
  if (Info.isIgnore())
    return Slot.asRValue();
  return emitVoidPtrVAArg(CGF, VAListAddr, Ty,
                          Info.isIndirect() || Info.isIndirectAliased(),
                          getContext().getTypeInfoInChars(Ty),
                          CharUnits::fromQuantity(4),
                          /*AllowHigherAlign=*/false, Slot);
}

// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
// handlers"; TC-ABI-012.
void TriCoreTargetCodeGenInfo::setTargetAttributes(const Decl *D,
                                                   llvm::GlobalValue *GV,
                                                   CodeGenModule &CGM) const {
  const auto *FD = dyn_cast_or_null<FunctionDecl>(D);
  if (!FD || GV->isDeclaration())
    return;
  auto *F = cast<llvm::Function>(GV);
  if (FD->hasAttr<TriCoreInterruptHandlerAttr>()) {
    F->addFnAttr("interrupt", "vector");
  } else if (FD->hasAttr<TriCoreTrapAttr>()) {
    F->addFnAttr("interrupt", "trap");
  } else if (const auto *Interrupt = FD->getAttr<TriCoreInterruptAttr>()) {
    F->addFnAttr("interrupt", "save");
    if (Interrupt->getPriority() != TriCoreInterruptAttr::DefaultPriority)
      F->addFnAttr("interrupt-priority",
                   llvm::utostr(Interrupt->getPriority()));
  } else {
    return;
  }
  F->addFnAttr(llvm::Attribute::NoInline);
}

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createTriCoreTargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<TriCoreTargetCodeGenInfo>(CGM.getTypes());
}
