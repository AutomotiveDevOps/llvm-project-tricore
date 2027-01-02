//===-- TriCoreTargetMachine.cpp - TriCore target machine -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation"; TC-CG-001,
// TC-SEL-003.
//
//===----------------------------------------------------------------------===//

#include "TriCoreTargetMachine.h"
#include "TargetInfo/TriCoreTargetInfo.h"
#include "TriCore.h"
#include "TriCoreMachineFunctionInfo.h"
#include "TriCoreTargetTransformInfo.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/PassRegistry.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/TargetParser/TriCoreTargetParser.h"

using namespace llvm;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeTriCoreTarget() {
  RegisterTargetMachine<TriCoreTargetMachine> X(getTheTriCoreTarget());
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeTriCoreAddressRegistersPass(PR);
  initializeTriCoreAsmPrinterPass(PR);
  initializeTriCoreDAGToDAGISelLegacyPass(PR);
  initializeTriCoreLoopCountersPass(PR);
}

namespace {

class TriCoreTargetObjectFile : public TargetLoweringObjectFileELF {
public:
  // "#pragma section" puts constants and variables into one section, which has
  // to be writable. "#pragma clang section" does not allow the same name for
  // both.
  //
  // Reference: plans/20270101_214109_tricore-firmware-fixes.md, "Section
  // pragma".
  MCSection *getExplicitSectionGlobal(const GlobalObject *GO, SectionKind Kind,
                                      const TargetMachine &TM) const override {
    auto *GV = dyn_cast<GlobalVariable>(GO);
    if (GV && !GV->hasSection()) {
      AttributeSet Attrs = GV->getAttributes();
      Attribute Data = Attrs.getAttribute("data-section");
      if (Data.isValid() &&
          Data.getValueAsString() ==
              Attrs.getAttribute("rodata-section").getValueAsString())
        Kind = SectionKind::getData();
    }
    return TargetLoweringObjectFileELF::getExplicitSectionGlobal(GO, Kind, TM);
  }
};

} // namespace

TriCoreTargetMachine::TriCoreTargetMachine(const Target &T, const Triple &TT,
                                           StringRef CPU, StringRef FS,
                                           const TargetOptions &Options,
                                           std::optional<Reloc::Model> RM,
                                           std::optional<CodeModel::Model> CM,
                                           CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT, CPU, FS, Options,
                               RM.value_or(Reloc::Static),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<TriCoreTargetObjectFile>()) {
  initAsmInfo();
}

const TriCoreSubtarget *
TriCoreTargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");
  StringRef CPU = CPUAttr.isValid() ? CPUAttr.getValueAsString() : TargetCPU;
  StringRef FS = FSAttr.isValid() ? FSAttr.getValueAsString() : TargetFS;

  // There is no default, because the user has to know what the code runs on.
  if (CPU.empty())
    reportFatalUsageError("no TriCore CPU selected; use -mcpu");
  // Chip names select the core of the chip.
  if (StringRef Core = TriCore::resolveCPU(CPU); !Core.empty())
    CPU = Core;

  std::unique_ptr<TriCoreSubtarget> &STI =
      Subtargets[(CPU + "/" + FS).str()];
  if (!STI)
    STI = std::make_unique<TriCoreSubtarget>(TargetTriple, CPU, FS, *this);
  return STI.get();
}

MachineFunctionInfo *TriCoreTargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return TriCoreMachineFunctionInfo::create<TriCoreMachineFunctionInfo>(
      Allocator, F, STI);
}

TargetTransformInfo
TriCoreTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<TriCoreTTIImpl>(this, F));
}

namespace {

class TriCorePassConfig : public TargetPassConfig {
public:
  TriCorePassConfig(TriCoreTargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  void addIRPasses() override {
    addPass(createAtomicExpandLegacyPass());
    TargetPassConfig::addIRPasses();
  }
  bool addInstSelector() override {
    addPass(createTriCoreISelDag(getTM<TriCoreTargetMachine>(), getOptLevel()));
    return false;
  }
  // Before the generic passes, so that they remove what this one leaves over.
  void addMachineSSAOptimization() override {
    addPass(createTriCoreAddressRegistersPass());
    TargetPassConfig::addMachineSSAOptimization();
  }
  // Conditional branches reach 32 KiB.
  void addPreEmitPass() override {
    addPass(&BranchRelaxationPassID);
    // JNED and JNEI have no opposite, so branch relaxation must not see them.
    // They reach as far as the jumps that they replace.
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createTriCoreLoopCountersPass());
  }
};

} // namespace

TargetPassConfig *TriCoreTargetMachine::createPassConfig(PassManagerBase &PM) {
  return new TriCorePassConfig(*this, PM);
}
