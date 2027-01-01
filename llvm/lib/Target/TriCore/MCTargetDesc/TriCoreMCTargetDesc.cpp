//===-- TriCoreMCTargetDesc.cpp - TriCore MC descriptions -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreMCTargetDesc.h"
#include "TargetInfo/TriCoreTargetInfo.h"
#include "TriCoreInstPrinter.h"
#include "TriCoreMCAsmInfo.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCELFStreamer.h"
#include "llvm/MC/MCInstrAnalysis.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/TargetParser/TriCoreTargetParser.h"

using namespace llvm;

#define GET_INSTRINFO_MC_DESC
#define ENABLE_INSTR_PREDICATE_VERIFIER
#include "TriCoreGenInstrInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "TriCoreGenSubtargetInfo.inc"

#define GET_REGINFO_MC_DESC
#include "TriCoreGenRegisterInfo.inc"

namespace {

class TriCoreTargetELFStreamer : public MCTargetStreamer {
public:
  TriCoreTargetELFStreamer(MCStreamer &S) : MCTargetStreamer(S) {
    // Reference: TriCore EABI v2.9, e_flags table; TC-ELF-002.
    static_cast<MCELFStreamer &>(S).getWriter().setELFHeaderEFlags(
        ELF::EF_TRICORE_V1_6_2);
  }
};

class TriCoreMCInstrAnalysis : public MCInstrAnalysis {
public:
  explicit TriCoreMCInstrAnalysis(const MCInstrInfo *Info)
      : MCInstrAnalysis(Info) {}

  bool evaluateBranch(const MCInst &Inst, uint64_t Addr, uint64_t Size,
                      uint64_t &Target) const override {
    unsigned NumOps = Inst.getNumOperands();
    if (!NumOps || !Inst.getOperand(NumOps - 1).isImm())
      return false;
    int64_t Imm = Inst.getOperand(NumOps - 1).getImm();
    switch (Inst.getOpcode()) {
    case TriCore::JA_B:
    case TriCore::JLA_B:
    case TriCore::CALLA_B:
    case TriCore::FCALLA_B:
      Target = static_cast<uint32_t>(Imm);
      return true;
    }
    if (Info->get(Inst.getOpcode()).operands()[NumOps - 1].OperandType !=
        MCOI::OPERAND_PCREL)
      return false;
    Target = static_cast<uint32_t>(Addr + Imm);
    return true;
  }
};

} // namespace

static MCInstrInfo *createTriCoreMCInstrInfo() {
  auto *X = new MCInstrInfo();
  InitTriCoreMCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createTriCoreMCRegisterInfo(const Triple &TT) {
  auto *X = new MCRegisterInfo();
  InitTriCoreMCRegisterInfo(X, TriCore::A11);
  return X;
}

// Chip names select the core of the chip. Without a CPU the tools can still
// inspect objects, so every feature is on. The assembler asks for a CPU.
// Reference: TC-SEL-003.
static MCSubtargetInfo *
createTriCoreMCSubtargetInfo(const Triple &TT, StringRef CPU, StringRef FS) {
  if (CPU.empty())
    return createTriCoreMCSubtargetInfoImpl(TT, CPU, CPU,
                                            FS.empty() ? "+fpu" : FS);
  if (StringRef Core = TriCore::resolveCPU(CPU); !Core.empty())
    CPU = Core;
  return createTriCoreMCSubtargetInfoImpl(TT, CPU, CPU, FS);
}

static MCAsmInfo *createTriCoreMCAsmInfo(const MCRegisterInfo &MRI,
                                         const Triple &TT,
                                         const MCTargetOptions &Options) {
  auto *MAI = new TriCoreMCAsmInfo(TT, Options);
  MCRegister SP = TriCore::A10;
  MAI->addInitialFrameState(
      MCCFIInstruction::cfiDefCfa(nullptr, MRI.getDwarfRegNum(SP, true), 0));
  return MAI;
}

static MCInstPrinter *createTriCoreMCInstPrinter(const Triple &T,
                                                 unsigned SyntaxVariant,
                                                 const MCAsmInfo &MAI,
                                                 const MCInstrInfo &MII,
                                                 const MCRegisterInfo &MRI) {
  return new TriCoreInstPrinter(MAI, MII, MRI);
}

// LTO reads the symbols of module-level inline assembly with this streamer.
static MCTargetStreamer *createTriCoreNullTargetStreamer(MCStreamer &S) {
  return new MCTargetStreamer(S);
}

static MCTargetStreamer *
createTriCoreObjectTargetStreamer(MCStreamer &S, const MCSubtargetInfo &STI) {
  return new TriCoreTargetELFStreamer(S);
}

static MCInstrAnalysis *createTriCoreMCInstrAnalysis(const MCInstrInfo *Info) {
  return new TriCoreMCInstrAnalysis(Info);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeTriCoreTargetMC() {
  Target &T = getTheTriCoreTarget();
  TargetRegistry::RegisterMCAsmInfo(T, createTriCoreMCAsmInfo);
  TargetRegistry::RegisterMCInstrInfo(T, createTriCoreMCInstrInfo);
  TargetRegistry::RegisterMCRegInfo(T, createTriCoreMCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createTriCoreMCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createTriCoreMCInstPrinter);
  TargetRegistry::RegisterMCCodeEmitter(T, createTriCoreMCCodeEmitter);
  TargetRegistry::RegisterMCAsmBackend(T, createTriCoreAsmBackend);
  TargetRegistry::RegisterMCInstrAnalysis(T, createTriCoreMCInstrAnalysis);
  TargetRegistry::RegisterObjectTargetStreamer(
      T, createTriCoreObjectTargetStreamer);
  TargetRegistry::RegisterNullTargetStreamer(T,
                                             createTriCoreNullTargetStreamer);
}
