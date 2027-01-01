//===-- TriCoreInstrInfo.cpp - TriCore instruction information ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation";
// TC-CG-008, TC-CG-013.
//
//===----------------------------------------------------------------------===//

#include "TriCoreInstrInfo.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "TriCoreGenInstrInfo.inc"

TriCoreInstrInfo::TriCoreInstrInfo(const TriCoreSubtarget &STI)
    : TriCoreGenInstrInfo(STI, RI, TriCore::ADJCALLSTACKDOWN,
                          TriCore::ADJCALLSTACKUP) {}

//===----------------------------------------------------------------------===//
// Copies and stack slots
//===----------------------------------------------------------------------===//

bool TriCoreInstrInfo::hasShortOffset(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case TriCore::LD_D_BO:
  case TriCore::LD_DA_BO:
  case TriCore::ST_D_BO:
  case TriCore::ST_DA_BO:
  // The instruction in the text is unknown.
  case TriCore::INLINEASM:
  case TriCore::INLINEASM_BR:
    return true;
  }
  return false;
}

static bool isZeroOffsetSlot(const MachineInstr &MI, unsigned Op,
                             int &FrameIndex) {
  if (!MI.getOperand(Op).isFI() || !MI.getOperand(Op + 1).isImm() ||
      MI.getOperand(Op + 1).getImm())
    return false;
  FrameIndex = MI.getOperand(Op).getIndex();
  return true;
}

Register TriCoreInstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                               int &FrameIndex) const {
  switch (MI.getOpcode()) {
  case TriCore::LD_W_BOL:
  case TriCore::LD_A_BOL:
  case TriCore::LD_D_BO:
  case TriCore::LD_DA_BO:
    if (isZeroOffsetSlot(MI, 1, FrameIndex))
      return MI.getOperand(0).getReg();
  }
  return Register();
}

Register TriCoreInstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                              int &FrameIndex) const {
  switch (MI.getOpcode()) {
  case TriCore::ST_W_BOL:
  case TriCore::ST_A_BOL:
  case TriCore::ST_D_BO:
  case TriCore::ST_DA_BO:
    if (isZeroOffsetSlot(MI, 0, FrameIndex))
      return MI.getOperand(2).getReg();
  }
  return Register();
}

void TriCoreInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                   MachineBasicBlock::iterator I,
                                   const DebugLoc &DL, Register DestReg,
                                   Register SrcReg, bool KillSrc,
                                   bool RenamableDest,
                                   bool RenamableSrc) const {
  if (TriCore::ERRegClass.contains(DestReg, SrcReg)) {
    // The first source is the upper word.
    BuildMI(MBB, I, DL, get(TriCore::MOV_RR_EDD), DestReg)
        .addReg(RI.getSubReg(SrcReg, TriCore::sub_odd),
                getKillRegState(KillSrc))
        .addReg(RI.getSubReg(SrcReg, TriCore::sub_even),
                getKillRegState(KillSrc));
    return;
  }
  if (TriCore::PRRegClass.contains(DestReg, SrcReg)) {
    for (unsigned Sub : {TriCore::sub_even, TriCore::sub_odd})
      BuildMI(MBB, I, DL, get(TriCore::MOV_AA_RR), RI.getSubReg(DestReg, Sub))
          .addReg(RI.getSubReg(SrcReg, Sub), getKillRegState(KillSrc));
    return;
  }
  bool ToData = TriCore::DRRegClass.contains(DestReg);
  bool FromData = TriCore::DRRegClass.contains(SrcReg);
  if ((!ToData && !TriCore::ARRegClass.contains(DestReg)) ||
      (!FromData && !TriCore::ARRegClass.contains(SrcReg)))
    llvm_unreachable("no instruction copies between these registers");
  unsigned Opcode = ToData
                        ? (FromData ? TriCore::MOV_RR_DD : TriCore::MOV_D_RR)
                        : (FromData ? TriCore::MOV_A_RR : TriCore::MOV_AA_RR);
  BuildMI(MBB, I, DL, get(Opcode), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

static MachineMemOperand *getSlotOperand(MachineFunction &MF, int FI,
                                         MachineMemOperand::Flags Flags) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(MachinePointerInfo::getFixedStack(MF, FI),
                                 Flags, MFI.getObjectSize(FI),
                                 MFI.getObjectAlign(FI));
}

static unsigned getSlotOpcode(const TargetRegisterClass *RC, bool IsLoad) {
  if (TriCore::DRRegClass.hasSubClassEq(RC))
    return IsLoad ? TriCore::LD_W_BOL : TriCore::ST_W_BOL;
  if (TriCore::ARRegClass.hasSubClassEq(RC))
    return IsLoad ? TriCore::LD_A_BOL : TriCore::ST_A_BOL;
  if (TriCore::ERRegClass.hasSubClassEq(RC))
    return IsLoad ? TriCore::LD_D_BO : TriCore::ST_D_BO;
  if (TriCore::PRRegClass.hasSubClassEq(RC))
    return IsLoad ? TriCore::LD_DA_BO : TriCore::ST_DA_BO;
  llvm_unreachable("no stack slot for this register class");
}

void TriCoreInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, Register SrcReg,
    bool IsKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, I, MBB.findDebugLoc(I), get(getSlotOpcode(RC, false)))
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addReg(SrcReg, getKillRegState(IsKill))
      .addMemOperand(getSlotOperand(*MBB.getParent(), FrameIndex,
                                    MachineMemOperand::MOStore))
      .setMIFlag(Flags);
}

void TriCoreInstrInfo::loadRegFromStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, Register DestReg,
    int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    unsigned SubReg, MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, I, MBB.findDebugLoc(I), get(getSlotOpcode(RC, true)))
      .addReg(DestReg, RegState::Define, SubReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addMemOperand(getSlotOperand(*MBB.getParent(), FrameIndex,
                                    MachineMemOperand::MOLoad))
      .setMIFlag(Flags);
}

//===----------------------------------------------------------------------===//
// Branches
//===----------------------------------------------------------------------===//

// Return the branch with the opposite condition, or 0 if Opcode is no
// conditional branch that the code generator uses.
static unsigned getOppositeBranch(unsigned Opcode) {
  switch (Opcode) {
#define PAIR(A, B)                                                             \
  case TriCore::A:                                                             \
    return TriCore::B;                                                         \
  case TriCore::B:                                                             \
    return TriCore::A;
    PAIR(JEQ_BRR, JNE_BRR)
    PAIR(JEQ_BRC, JNE_BRC)
    PAIR(JLT_BRR, JGE_BRR)
    PAIR(JLT_BRC, JGE_BRC)
    PAIR(JLT_U_BRR, JGE_U_BRR)
    PAIR(JLT_U_BRC, JGE_U_BRC)
    PAIR(JEQ_A_BRR, JNE_A_BRR)
    PAIR(JZ_A_BRR, JNZ_A_BRR)
    PAIR(JZ_T_BRN, JNZ_T_BRN)
#undef PAIR
  }
  return 0;
}

// The target is the last explicit operand of every branch.
MachineBasicBlock *
TriCoreInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  return MI.getOperand(MI.getNumExplicitOperands() - 1).getMBB();
}

// The condition is the opcode of the branch and its operands without the
// target.
bool TriCoreInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                     MachineBasicBlock *&TBB,
                                     MachineBasicBlock *&FBB,
                                     SmallVectorImpl<MachineOperand> &Cond,
                                     bool AllowModify) const {
  TBB = FBB = nullptr;
  Cond.clear();

  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end() || !isUnpredicatedTerminator(*I))
    return false;

  // Code after an unconditional jump is never reached.
  if (AllowModify) {
    for (MachineInstr &MI : MBB.terminators()) {
      if (MI.getOpcode() != TriCore::J_B)
        continue;
      MBB.erase(std::next(MI.getIterator()), MBB.end());
      I = MBB.getLastNonDebugInstr();
      break;
    }
  }

  MachineInstr *Last = &*I;
  MachineInstr *First = nullptr;
  for (MachineInstr &MI : MBB.terminators()) {
    if (&MI == Last || MI.isDebugInstr())
      continue;
    // At most two branches can be described.
    if (First)
      return true;
    First = &MI;
  }

  auto ParseCondition = [&](MachineInstr &MI) {
    Cond.push_back(MachineOperand::CreateImm(MI.getOpcode()));
    for (unsigned Op = 0, E = MI.getNumExplicitOperands() - 1; Op != E; ++Op)
      Cond.push_back(MI.getOperand(Op));
    TBB = getBranchDestBlock(MI);
  };
  if (!First) {
    if (Last->getOpcode() == TriCore::J_B) {
      TBB = getBranchDestBlock(*Last);
      return false;
    }
    if (!getOppositeBranch(Last->getOpcode()))
      return true;
    ParseCondition(*Last);
    return false;
  }
  if (!getOppositeBranch(First->getOpcode()) ||
      Last->getOpcode() != TriCore::J_B)
    return true;
  ParseCondition(*First);
  FBB = getBranchDestBlock(*Last);
  return false;
}

unsigned TriCoreInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                        int *BytesRemoved) const {
  unsigned Count = 0;
  int Bytes = 0;
  while (true) {
    MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
    if (I == MBB.end() || (I->getOpcode() != TriCore::J_B &&
                           !getOppositeBranch(I->getOpcode())))
      break;
    Bytes += getInstSizeInBytes(*I);
    I->eraseFromParent();
    ++Count;
  }
  if (BytesRemoved)
    *BytesRemoved = Bytes;
  return Count;
}

unsigned TriCoreInstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  assert(TBB && "a fallthrough needs no branch");
  unsigned Count = 0;
  int Bytes = 0;
  auto Add = [&](MachineInstr &MI) {
    Bytes += getInstSizeInBytes(MI);
    ++Count;
  };
  if (Cond.empty()) {
    assert(!FBB && "an unconditional branch has one target");
    Add(*BuildMI(&MBB, DL, get(TriCore::J_B)).addMBB(TBB));
  } else {
    MachineInstrBuilder MIB = BuildMI(&MBB, DL, get(Cond[0].getImm()));
    for (const MachineOperand &MO : Cond.drop_front())
      MIB.add(MO);
    Add(*MIB.addMBB(TBB));
    if (FBB)
      Add(*BuildMI(&MBB, DL, get(TriCore::J_B)).addMBB(FBB));
  }
  if (BytesAdded)
    *BytesAdded = Bytes;
  return Count;
}

bool TriCoreInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  Cond[0].setImm(getOppositeBranch(Cond[0].getImm()));
  return false;
}

// Sizes are those of the 32-bit encodings. The emitted code can be shorter,
// never longer.
unsigned TriCoreInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  if (MI.isInlineAsm()) {
    const MachineFunction &MF = *MI.getMF();
    return getInlineAsmLength(MI.getOperand(0).getSymbolName(),
                              MF.getTarget().getMCAsmInfo());
  }
  return MI.getDesc().getSize();
}

bool TriCoreInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                             int64_t BrOffset) const {
  // Shorter encodings in front of an aligned block can move a branch away from
  // its target by less than the alignment.
  const int64_t Margin = 256;
  int64_t Limit = BranchOpc == TriCore::J_B ? 1 << 24 : 1 << 15;
  return BrOffset >= -Limit + Margin && BrOffset < Limit - Margin;
}

void TriCoreInstrInfo::insertIndirectBranch(MachineBasicBlock &MBB,
                                            MachineBasicBlock &NewDestBB,
                                            MachineBasicBlock &RestoreBB,
                                            const DebugLoc &DL,
                                            int64_t BrOffset,
                                            RegScavenger *RS) const {
  MachineRegisterInfo &MRI = MBB.getParent()->getRegInfo();
  Register Virtual = MRI.createVirtualRegister(&TriCore::ARRegClass);
  MachineInstr &First = *BuildMI(&MBB, DL, get(TriCore::MOVH_A_RLC), Virtual)
                             .addMBB(&NewDestBB, TriCoreII::MO_HI);
  BuildMI(&MBB, DL, get(TriCore::LEA_BOL), Virtual)
      .addReg(Virtual)
      .addMBB(&NewDestBB, TriCoreII::MO_LO);
  BuildMI(&MBB, DL, get(TriCore::JI_RR)).addReg(Virtual, RegState::Kill);

  RS->enterBasicBlockEnd(MBB);
  Register Reg = RS->scavengeRegisterBackwards(
      TriCore::ARRegClass, First.getIterator(), /*RestoreAfter=*/false,
      /*SPAdj=*/0, /*AllowSpill=*/false);
  if (!Reg)
    reportFatalUsageError("a branch is out of range and no address register is "
                          "free for an indirect jump");
  RS->setRegUsed(Reg);
  MRI.replaceRegWith(Virtual, Reg);
  MRI.clearVirtRegs();
}

std::pair<unsigned, unsigned>
TriCoreInstrInfo::decomposeMachineOperandsTargetFlags(unsigned TF) const {
  return {TF, 0};
}

ArrayRef<std::pair<unsigned, const char *>>
TriCoreInstrInfo::getSerializableDirectMachineOperandTargetFlags() const {
  static const std::pair<unsigned, const char *> Flags[] = {
      {TriCoreII::MO_HI, "tricore-hi"}, {TriCoreII::MO_LO, "tricore-lo"}};
  return Flags;
}
