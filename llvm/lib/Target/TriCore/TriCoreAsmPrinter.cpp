//===-- TriCoreAsmPrinter.cpp - TriCore assembly printer ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation"; TC-CG-001.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreInstPrinter.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TargetInfo/TriCoreTargetInfo.h"
#include "TriCore.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {

class TriCoreAsmPrinter : public AsmPrinter {
public:
  static char ID;

  TriCoreAsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "TriCore Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override {
    MCInst Inst;
    lowerTriCoreInstruction(*MI, Inst, *this);
    EmitToStreamer(*OutStreamer, Inst);
  }

  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &OS) override;
  bool PrintAsmMemoryOperand(const MachineInstr *MI, unsigned OpNo,
                             const char *ExtraCode, raw_ostream &OS) override;
};

} // namespace

bool TriCoreAsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                        const char *ExtraCode,
                                        raw_ostream &OS) {
  const MachineOperand &MO = MI->getOperand(OpNo);
  // The modifiers of GCC: A is a pair, and L and H are its two registers. The
  // lower one is the default.
  //
  // Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md,
  // "Operands"; TC-IR-008.
  char Part = 0;
  if (ExtraCode && ExtraCode[0]) {
    Part = ExtraCode[0];
    if (ExtraCode[1] || !StringRef("ALH").contains(Part))
      return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS);
  }
  switch (MO.getType()) {
  case MachineOperand::MO_Register: {
    Register Reg = MO.getReg();
    if (TriCore::ERRegClass.contains(Reg)) {
      const TargetRegisterInfo &TRI = *MF->getSubtarget().getRegisterInfo();
      if (Part != 'A')
        Reg = TRI.getSubReg(Reg,
                            Part == 'H' ? TriCore::sub_odd : TriCore::sub_even);
    } else if (Part == 'A' || Part == 'H') {
      // The next register belongs to another value.
      return true;
    }
    OS << '%' << TriCoreInstPrinter::getRegisterName(Reg);
    return false;
  }
  case MachineOperand::MO_Immediate:
    if (Part == 'A')
      return true;
    OS << (Part == 'H'   ? MO.getImm() >> 32
           : Part == 'L' ? SignExtend64<32>(MO.getImm())
                         : MO.getImm());
    return false;
  case MachineOperand::MO_GlobalAddress:
    if (Part)
      return true;
    PrintSymbolOperand(MO, OS);
    return false;
  default:
    return true;
  }
}

bool TriCoreAsmPrinter::PrintAsmMemoryOperand(const MachineInstr *MI,
                                              unsigned OpNo,
                                              const char *ExtraCode,
                                              raw_ostream &OS) {
  if (ExtraCode && ExtraCode[0])
    return true;
  Register Base = MI->getOperand(OpNo).getReg();
  OS << "[%" << TriCoreInstPrinter::getRegisterName(Base) << ']'
     << MI->getOperand(OpNo + 1).getImm();
  return false;
}

char TriCoreAsmPrinter::ID = 0;

INITIALIZE_PASS(TriCoreAsmPrinter, "tricore-asm-printer",
                "TriCore Assembly Printer", false, false)

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeTriCoreAsmPrinter() {
  RegisterAsmPrinter<TriCoreAsmPrinter> X(getTheTriCoreTarget());
}
