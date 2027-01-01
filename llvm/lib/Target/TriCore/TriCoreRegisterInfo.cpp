//===-- TriCoreRegisterInfo.cpp - TriCore register information ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation";
// TC-ABI-002, TC-ABI-009, TC-CG-010.
//
//===----------------------------------------------------------------------===//

#include "TriCoreRegisterInfo.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCoreFrameLowering.h"
#include "TriCoreInstrInfo.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "TriCoreGenRegisterInfo.inc"

TriCoreRegisterInfo::TriCoreRegisterInfo()
    : TriCoreGenRegisterInfo(TriCore::A11) {}

// CALL and RET save and restore the upper context, so a function never saves a
// register itself.
const MCPhysReg *
TriCoreRegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  static const MCPhysReg None[] = {0};
  return None;
}

const uint32_t *
TriCoreRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                          CallingConv::ID CC) const {
  return CSR_RegMask;
}

BitVector
TriCoreRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  // Reference: TriCore EABI v2.9, 2.2.1.4. A0, A1, A8 and A9 are system global.
  for (MCRegister Reg : {TriCore::A0, TriCore::A1, TriCore::A8, TriCore::A9,
                         TriCore::A10, TriCore::A11, TriCore::PCXI, TriCore::PC,
                         TriCore::FCX})
    markSuperRegs(Reserved, Reg);
  if (MF.getSubtarget().getFrameLowering()->hasFP(MF))
    markSuperRegs(Reserved, getFrameRegister(MF));
  if (hasBasePointer(MF))
    markSuperRegs(Reserved, getBaseRegister());
  return Reserved;
}

Register
TriCoreRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return MF.getSubtarget().getFrameLowering()->hasFP(MF) ? TriCore::A14
                                                         : TriCore::A10;
}

bool TriCoreRegisterInfo::hasBasePointer(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return hasStackRealignment(MF) &&
         (MFI.hasVarSizedObjects() || MFI.hasOpaqueSPAdjustment());
}

Register TriCoreRegisterInfo::getBaseRegister() const { return TriCore::A13; }

bool TriCoreRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                              int SPAdj, unsigned FIOperandNum,
                                              RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  const DebugLoc &DL = MI.getDebugLoc();

  Register Base;
  int FI = MI.getOperand(FIOperandNum).getIndex();
  MachineOperand &OffsetOp = MI.getOperand(FIOperandNum + 1);
  int64_t Offset =
      MF.getSubtarget()
          .getFrameLowering()
          ->getFrameIndexReference(MF, FI, Base)
          .getFixed() +
      OffsetOp.getImm();
  if (Base == TriCore::A10)
    Offset += SPAdj;

  bool IsShort = TriCoreInstrInfo::hasShortOffset(MI);
  bool Killed = false;
  auto Move = [&](unsigned Opcode, int64_t Imm) {
    // LEA can build the address in its own result.
    Register Reg = MI.getOpcode() == TriCore::LEA_BOL
                       ? MI.getOperand(0).getReg()
                       : MRI.createVirtualRegister(&TriCore::ARRegClass);
    BuildMI(MBB, II, DL, TII.get(Opcode), Reg)
        .addReg(Base, getKillRegState(Killed))
        .addImm(Imm);
    Base = Reg;
    Killed = true;
  };
  if (!isInt<16>(Offset)) {
    Move(TriCore::ADDIH_A_RLC, (Offset + 0x8000) >> 16 & 0xffff);
    Offset = SignExtend64<16>(Offset);
  }
  if (IsShort && !isInt<10>(Offset)) {
    Move(TriCore::LEA_BOL, Offset);
    Offset = 0;
  }
  MI.getOperand(FIOperandNum)
      .ChangeToRegister(Base, /*isDef=*/false, /*isImp=*/false, Killed);
  OffsetOp.ChangeToImmediate(Offset);
  return false;
}
