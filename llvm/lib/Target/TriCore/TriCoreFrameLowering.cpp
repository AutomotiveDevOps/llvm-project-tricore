//===-- TriCoreFrameLowering.cpp - TriCore stack frames -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation";
// TriCore EABI v2.9, 2.2.2; TC-ABI-007, TC-CG-010.
//
// From high to low addresses, a frame holds the local variables and spill slots
// and then the arguments of called functions. CALL saves all registers that
// must survive, so there is no register save area.
//
//===----------------------------------------------------------------------===//

#include "TriCoreFrameLowering.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCoreInstrInfo.h"
#include "TriCoreMachineFunctionInfo.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/MC/MCDwarf.h"
#include <algorithm>

using namespace llvm;

bool TriCoreFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.disableFramePointerElim() ||
         MFI.hasVarSizedObjects() || MFI.isFrameAddressTaken() ||
         MFI.hasOpaqueSPAdjustment() ||
         MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF);
}

bool TriCoreFrameLowering::hasReservedCallFrame(
    const MachineFunction &MF) const {
  return !MF.getFrameInfo().hasVarSizedObjects();
}

// SVLCX, BISR and RSLCX name all registers of the lower context. Their values
// belong to the interrupted code, or nobody needs them.
static void ignoreRegisterValues(MachineInstr &MI) {
  for (MachineOperand &MO : MI.implicit_operands())
    if (MO.isUse())
      MO.setIsUndef();
}

// An interrupt or trap saves only the upper context.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
// handlers"; volume 1 of the core architecture manual, 5.1.3 and 6.2.5;
// TC-ABI-013.
static void saveLowerContext(MachineFunction &MF, MachineBasicBlock &MBB,
                             MachineBasicBlock::iterator I) {
  using Kind = TriCoreMachineFunctionInfo::HandlerKind;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  Kind Handler = MF.getInfo<TriCoreMachineFunctionInfo>()->getHandlerKind();
  if (Handler != Kind::Interrupt && Handler != Kind::Trap)
    return;

  const Function &F = MF.getFunction();
  bool HasPriority = F.hasFnAttribute("interrupt-priority");
  MachineInstrBuilder Save =
      BuildMI(MBB, I, DebugLoc(),
              TII.get(HasPriority ? TriCore::BISR_SC : TriCore::SVLCX_SYS));
  if (HasPriority)
    Save.addImm(F.getFnAttributeAsParsedInteger("interrupt-priority"));
  Save.setMIFlag(MachineInstr::FrameSetup);
  ignoreRegisterValues(*Save);

  // The hardware gives the trap identification number in D15. The function
  // expects its first argument in D4.
  if (Handler == Kind::Trap && MBB.isLiveIn(TriCore::D4)) {
    BuildMI(MBB, I, DebugLoc(), TII.get(TriCore::MOV_RR_DD), TriCore::D4)
        .addReg(TriCore::D15)
        .setMIFlag(MachineInstr::FrameSetup);
    MBB.removeLiveIn(TriCore::D4);
    MBB.addLiveIn(TriCore::D15);
  }
}

void TriCoreFrameLowering::emitPrologue(MachineFunction &MF,
                                        MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const TriCoreInstrInfo &TII =
      *MF.getSubtarget<TriCoreSubtarget>().getInstrInfo();
  const TriCoreRegisterInfo &TRI = TII.getRegisterInfo();
  MachineBasicBlock::iterator I = MBB.begin();
  DebugLoc DL;
  saveLowerContext(MF, MBB, I);
  auto Build = [&](unsigned Opcode, Register Dest) {
    return BuildMI(MBB, I, DL, TII.get(Opcode), Dest)
        .setMIFlag(MachineInstr::FrameSetup);
  };

  // The CFA is the stack pointer at entry. The saved registers are in a context
  // save area, which this frame information does not describe. RET restores the
  // stack pointer, so the epilogue needs no frame information.
  auto BuildCFI = [&](const MCCFIInstruction &CFI) {
    if (!MF.needsFrameMoves())
      return;
    BuildMI(MBB, I, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(MF.addFrameInst(CFI))
        .setMIFlag(MachineInstr::FrameSetup);
  };

  // The frame pointer holds the stack pointer at entry. That is also the
  // address of the first argument on the stack.
  if (hasFP(MF)) {
    Register FP = TRI.getFrameRegister(MF);
    Build(TriCore::MOV_AA_RR, FP).addReg(TriCore::A10);
    BuildCFI(MCCFIInstruction::createDefCfaRegister(
        nullptr, TRI.getDwarfRegNum(FP, true)));
  }

  int64_t Size = MFI.getStackSize();
  bool Realign = TRI.hasStackRealignment(MF);
  if (!Size && !Realign)
    return;

  // The stack pointer changes only once, because an interrupt may use the
  // stack at any time. The upper context is free at entry, so A15 and D15 can
  // be overwritten.
  Register Dest = Realign ? TriCore::A15 : TriCore::A10;
  if (isUInt<8>(Size) && !Realign) {
    BuildMI(MBB, I, DL, TII.get(TriCore::SUB_A_SC))
        .addImm(Size)
        .setMIFlag(MachineInstr::FrameSetup);
  } else if (isInt<16>(-Size)) {
    Build(TriCore::LEA_BOL, Dest).addReg(TriCore::A10).addImm(-Size);
  } else {
    Build(TriCore::MOVH_A_RLC, TriCore::A15)
        .addImm((Size + 0x8000) >> 16 & 0xffff);
    Build(TriCore::LEA_BOL, TriCore::A15)
        .addReg(TriCore::A15, RegState::Kill)
        .addImm(SignExtend64<16>(Size));
    Build(TriCore::SUB_A_RR, Dest)
        .addReg(TriCore::A10)
        .addReg(TriCore::A15, RegState::Kill);
  }
  if (!hasFP(MF))
    BuildCFI(MCCFIInstruction::cfiDefCfaOffset(nullptr, Size));
  if (Realign) {
    // Clear the lower bits of the new stack pointer.
    Build(TriCore::MOV_D_RR, TriCore::D15)
        .addReg(TriCore::A15, RegState::Kill);
    Build(TriCore::INSERT_RCPW, TriCore::D15)
        .addReg(TriCore::D15, RegState::Kill)
        .addImm(0)
        .addImm(0)
        .addImm(Log2(MFI.getMaxAlign()));
    Build(TriCore::MOV_A_RR, TriCore::A10)
        .addReg(TriCore::D15, RegState::Kill);
  }
  if (TRI.hasBasePointer(MF))
    Build(TriCore::MOV_AA_RR, TRI.getBaseRegister()).addReg(TriCore::A10);
}

// RET and RFE restore the stack pointer. A handler must first restore the lower
// context, whoever saved it.
void TriCoreFrameLowering::emitEpilogue(MachineFunction &MF,
                                        MachineBasicBlock &MBB) const {
  if (!MF.getInfo<TriCoreMachineFunctionInfo>()->isHandler())
    return;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  MachineBasicBlock::iterator Return = MBB.getFirstTerminator();
  assert(Return != MBB.end() && Return->isReturn() && "no return");
  MachineInstr *Restore =
      BuildMI(MBB, Return, Return->getDebugLoc(), TII.get(TriCore::RSLCX_SYS))
          .setMIFlag(MachineInstr::FrameDestroy);
  ignoreRegisterValues(*Restore);
  BuildMI(MBB, Return, Return->getDebugLoc(), TII.get(TriCore::RFE_SYS))
      .setMIFlag(MachineInstr::FrameDestroy);
  MBB.erase(Return);
}

StackOffset
TriCoreFrameLowering::getFrameIndexReference(const MachineFunction &MF, int FI,
                                             Register &FrameReg) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const auto &TRI = static_cast<const TriCoreRegisterInfo &>(
      *MF.getSubtarget().getRegisterInfo());
  int64_t Offset = MFI.getObjectOffset(FI);

  // The distance between the frame pointer and the local variables is unknown
  // when the frame is realigned.
  if (hasFP(MF) &&
      (MFI.isFixedObjectIndex(FI) || !TRI.hasStackRealignment(MF))) {
    FrameReg = TRI.getFrameRegister(MF);
    return StackOffset::getFixed(Offset);
  }
  FrameReg =
      TRI.hasBasePointer(MF) ? TRI.getBaseRegister() : Register(TriCore::A10);
  return StackOffset::getFixed(Offset + MFI.getStackSize());
}

MachineBasicBlock::iterator TriCoreFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  if (!hasReservedCallFrame(MF)) {
    const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
    int64_t Amount = alignTo(I->getOperand(0).getImm(), getStackAlign());
    if (I->getOpcode() == TriCore::ADJCALLSTACKDOWN)
      Amount = -Amount;
    // Steps in one direction keep the stack pointer valid for interrupts.
    while (Amount) {
      int64_t Step = std::clamp<int64_t>(Amount, -32760, 32760);
      BuildMI(MBB, I, I->getDebugLoc(), TII.get(TriCore::LEA_BOL), TriCore::A10)
          .addReg(TriCore::A10)
          .addImm(Step);
      Amount -= Step;
    }
  }
  return MBB.erase(I);
}

// A large frame needs an address register to reach some of its slots. Keep a
// slot for the case in which all of them are in use.
void TriCoreFrameLowering::processFunctionBeforeFrameFinalized(
    MachineFunction &MF, RegScavenger *RS) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  int64_t Reach = MFI.estimateStackSize(MF) + 64;
  int64_t Incoming = 0;
  for (int FI = MFI.getObjectIndexBegin(); FI < 0; ++FI)
    Incoming = std::max(Incoming, MFI.getObjectOffset(FI));
  Reach += Incoming;

  bool NeedsSlot = !isInt<16>(Reach);
  if (!NeedsSlot && !isInt<10>(Reach))
    for (const MachineBasicBlock &MBB : MF)
      for (const MachineInstr &MI : MBB)
        NeedsSlot |= TriCoreInstrInfo::hasShortOffset(MI) &&
                     any_of(MI.operands(), [](const MachineOperand &MO) {
                       return MO.isFI();
                     });
  if (NeedsSlot)
    RS->addScavengingFrameIndex(
        MFI.CreateSpillStackObject(/*Size=*/4, Align(4)));
}
