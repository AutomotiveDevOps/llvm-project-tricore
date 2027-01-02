//===-- TriCoreLoopCounters.cpp - Count and jump in one instruction -------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// JNED compares a register with a constant, jumps if they are different, and
// then decrements the register. JNEI increments it. This pass replaces
//
//   add %d2, -1                     jned %d2, 1, loop
//   jne %d2, 0, loop          by
//
// The jump compares the value before the addition, so the constant changes too.
// The pass runs after register allocation, because these instructions are
// terminators that define a register.
//
// Plans: 21@plans/20270101_223954_array-loops-post-increment.md
// Reference: architecture manual volume 2, pages 3-145 and 3-146.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreSubtarget.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-loop-counters"
#define PASS_NAME "TriCore loop counter selection"

STATISTIC(NumCounters, "Number of additions joined with a jump");

namespace {

class TriCoreLoopCounters : public MachineFunctionPass {
public:
  static char ID;
  TriCoreLoopCounters() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override { return PASS_NAME; }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char TriCoreLoopCounters::ID = 0;

INITIALIZE_PASS(TriCoreLoopCounters, DEBUG_TYPE, PASS_NAME, false, false)

FunctionPass *llvm::createTriCoreLoopCountersPass() {
  return new TriCoreLoopCounters();
}

// An addition of 1 or -1 to the register, whose status bits are not used.
static bool isCount(const MachineInstr &MI, Register Counter) {
  return MI.getOpcode() == TriCore::ADD_RC &&
         MI.getOperand(0).getReg() == Counter &&
         MI.getOperand(1).getReg() == Counter && MI.getOperand(2).isImm() &&
         (MI.getOperand(2).getImm() == 1 || MI.getOperand(2).getImm() == -1) &&
         all_of(MI.implicit_operands(), [](const MachineOperand &MO) {
           return !MO.isReg() || !MO.isDef() || MO.isDead();
         });
}

static bool joinCounter(MachineBasicBlock &MBB, const TargetInstrInfo &TII,
                        const TargetRegisterInfo &TRI) {
  auto Jump = MBB.getFirstTerminator();
  if (Jump == MBB.end() || Jump->getOpcode() != TriCore::JNE_BRC ||
      !Jump->getOperand(1).isImm())
    return false;
  Register Counter = Jump->getOperand(0).getReg();

  // Nothing between the addition and the jump may use the counter.
  SmallVector<MachineInstr *, 2> DebugUses;
  MachineInstr *Count = nullptr;
  for (MachineInstr &MI : reverse(make_range(MBB.begin(), Jump))) {
    if (MI.isDebugInstr()) {
      if (MI.isDebugValue() && MI.hasDebugOperandForReg(Counter))
        DebugUses.push_back(&MI);
      continue;
    }
    if (isCount(MI, Counter)) {
      Count = &MI;
      break;
    }
    if (MI.readsRegister(Counter, &TRI) || MI.modifiesRegister(Counter, &TRI))
      return false;
  }
  if (!Count)
    return false;
  int64_t Step = Count->getOperand(2).getImm();
  int64_t Last = Jump->getOperand(1).getImm() - Step;
  if (!isInt<4>(Last))
    return false;

  BuildMI(MBB, Jump, Jump->getDebugLoc(),
          TII.get(Step < 0 ? TriCore::JNED_BRC : TriCore::JNEI_BRC), Counter)
      .addReg(Counter)
      .addImm(Last)
      .add(Jump->getOperand(2));
  Jump->eraseFromParent();
  Count->eraseFromParent();
  // The register does not have the new value there any more.
  for (MachineInstr *MI : DebugUses)
    MI->setDebugValueUndef();
  ++NumCounters;
  return true;
}

bool TriCoreLoopCounters::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  const TargetSubtargetInfo &STI = MF.getSubtarget();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    Changed |= joinCounter(MBB, *STI.getInstrInfo(), *STI.getRegisterInfo());
  return Changed;
}
