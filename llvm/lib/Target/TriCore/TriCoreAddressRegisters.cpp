//===-- TriCoreAddressRegisters.cpp - Keep pointers in address registers --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Instruction selection puts every 32-bit value into a data register, and each
// use as an address is a copy to an address register. This pass runs on SSA
// form directly after it. It collects values that are connected by phis,
// copies, additions and comparisons. Such a group moves to address registers if
// that removes more instructions than it adds, weighted by block frequency.
//
// Every instruction can stay in a group. If it has no form for address
// registers, a copy connects it, and the copy is part of the cost.
//
// Reference: plans/20270101_214109_tricore-firmware-fixes.md, "Fixes";
// TC-CG-002, TC-CG-005. Architecture manual volume 1, 2.2.1 (alignment of LD.A
// and ST.A).
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreSubtarget.h"
#include "llvm/ADT/EquivalenceClasses.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineBlockFrequencyInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/InitializePasses.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-address-registers"
#define PASS_NAME "TriCore address register selection"

STATISTIC(NumGroups, "Number of value groups moved to address registers");

namespace {

class TriCoreAddressRegisters : public MachineFunctionPass {
public:
  static char ID;
  TriCoreAddressRegisters() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override { return PASS_NAME; }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<MachineBlockFrequencyInfoWrapperPass>();
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setIsSSA();
  }
  bool runOnMachineFunction(MachineFunction &MF) override;

private:
  MachineRegisterInfo *MRI = nullptr;
  const TargetInstrInfo *TII = nullptr;
  const MachineBlockFrequencyInfo *MBFI = nullptr;
  // The base operand of each ADD of two registers. It is found before the first
  // conversion, because a conversion changes register classes.
  DenseMap<const MachineInstr *, unsigned> AddBases;

  bool isData(Register Reg) const {
    return Reg.isVirtual() && MRI->getRegClass(Reg) == &TriCore::DRRegClass;
  }
  bool isAddress(Register Reg) const {
    return Reg.isVirtual() ? MRI->getRegClass(Reg) == &TriCore::ARRegClass
                           : TriCore::ARRegClass.contains(Reg);
  }
  double frequency(const MachineBasicBlock *MBB) const {
    return double(MBFI->getBlockFreq(MBB).getFrequency());
  }
  double frequency(const MachineInstr &MI) const {
    return frequency(MI.getParent());
  }

  void findAddBases(const MachineFunction &MF);
  unsigned getPointerOperand(const MachineInstr &Def) const;
  bool canDefineAddress(const MachineInstr &Def) const;
  bool canUseAddress(const MachineOperand &Use) const;
  double getGain(ArrayRef<Register> Group) const;
  void convert(ArrayRef<Register> Group);
  void convertDef(MachineInstr &Def);
  void convertUse(MachineInstr &User);
};

} // namespace

char TriCoreAddressRegisters::ID = 0;

INITIALIZE_PASS_BEGIN(TriCoreAddressRegisters, DEBUG_TYPE, PASS_NAME, false,
                      false)
INITIALIZE_PASS_DEPENDENCY(MachineBlockFrequencyInfoWrapperPass)
INITIALIZE_PASS_END(TriCoreAddressRegisters, DEBUG_TYPE, PASS_NAME, false,
                    false)

FunctionPass *llvm::createTriCoreAddressRegistersPass() {
  return new TriCoreAddressRegisters();
}

// The instructions for address registers do not write the status bits.
static bool definesStatus(const MachineInstr &MI) {
  return any_of(MI.implicit_operands(), [](const MachineOperand &MO) {
    return MO.isReg() && MO.isDef() && !MO.isDead();
  });
}

static bool isWordAligned(const MachineInstr &MI) {
  return MI.hasOneMemOperand() &&
         (*MI.memoperands_begin())->getAlign() >= Align(4);
}

// One operand of an ADD is the base and the other one is the index. The base
// usually comes from an address register.
void TriCoreAddressRegisters::findAddBases(const MachineFunction &MF) {
  AddBases.clear();
  for (const MachineBasicBlock &MBB : MF)
    for (const MachineInstr &MI : MBB) {
      if (MI.getOpcode() != TriCore::ADD_RR || definesStatus(MI))
        continue;
      for (unsigned Op : {1, 2}) {
        const MachineInstr *Source =
            MRI->getVRegDef(MI.getOperand(Op).getReg());
        if (Source && Source->isCopy() && !Source->getOperand(1).getSubReg() &&
            isAddress(Source->getOperand(1).getReg())) {
          AddBases[&MI] = Op;
          break;
        }
      }
    }
}

// Return the operand that is the base of an address calculation, or 0.
unsigned
TriCoreAddressRegisters::getPointerOperand(const MachineInstr &Def) const {
  switch (Def.getOpcode()) {
  case TriCore::ADD_RC:
  case TriCore::ADDI_RLC:
  case TriCore::MADD_RCR_DDDi:
  case TriCore::MADD_RRR2_DDDD:
    return definesStatus(Def) ? 0 : 1;
  case TriCore::ADD_RR:
    return AddBases.lookup(&Def);
  }
  return 0;
}

bool TriCoreAddressRegisters::canDefineAddress(const MachineInstr &Def) const {
  switch (Def.getOpcode()) {
  case TriCore::PHI:
  case TriCore::IMPLICIT_DEF:
  case TriCore::MOVH_RLC:
    return true;
  case TriCore::COPY: {
    const MachineOperand &Source = Def.getOperand(1);
    return !Source.getSubReg() &&
           (isAddress(Source.getReg()) || isData(Source.getReg()));
  }
  case TriCore::LD_W_BOL:
    return isWordAligned(Def);
  case TriCore::MOV_RLC_Di:
    return Def.getOperand(1).isImm() && isUInt<4>(Def.getOperand(1).getImm());
  default:
    return getPointerOperand(Def) != 0;
  }
}

// Can the instruction take the value from an address register, if the other
// registers of its group also change?
bool TriCoreAddressRegisters::canUseAddress(const MachineOperand &Use) const {
  const MachineInstr &MI = *Use.getParent();
  unsigned Op = Use.getOperandNo();
  switch (MI.getOpcode()) {
  case TriCore::PHI:
    return true;
  case TriCore::COPY:
    return !MI.getOperand(0).getSubReg() &&
           (isAddress(MI.getOperand(0).getReg()) ||
            isData(MI.getOperand(0).getReg()));
  case TriCore::ST_W_BOL:
    return Op == 2 && isWordAligned(MI);
  case TriCore::JEQ_BRC:
  case TriCore::JNE_BRC:
    return MI.getOperand(1).isImm() && !MI.getOperand(1).getImm();
  case TriCore::EQ_RC:
  case TriCore::NE_RC:
    return MI.getOperand(2).isImm() && !MI.getOperand(2).getImm();
  case TriCore::JEQ_BRR:
  case TriCore::JNE_BRR:
  case TriCore::EQ_RR:
  case TriCore::NE_RR:
    return true;
  default:
    return Op && Op == getPointerOperand(MI);
  }
}

// A value with a definition or a use that needs a data register gets a second
// register of this class, and one copy connects them.
double TriCoreAddressRegisters::getGain(ArrayRef<Register> Group) const {
  double Gain = 0;
  for (Register Reg : Group) {
    const MachineInstr &Def = *MRI->getVRegDef(Reg);
    bool DataDef = !canDefineAddress(Def);
    if (DataDef)
      Gain -= frequency(Def);
    else if (Def.isCopy() && isAddress(Def.getOperand(1).getReg()))
      Gain += frequency(Def);
    // The product needs an instruction of its own.
    else if (Def.getOpcode() == TriCore::MADD_RCR_DDDi ||
             Def.getOpcode() == TriCore::MADD_RRR2_DDDD)
      Gain -= frequency(Def);
    // A phi can mix the classes. It then needs a copy in the previous block.
    if (Def.isPHI())
      for (unsigned Op = 1, E = Def.getNumOperands(); Op != E; Op += 2)
        if (isAddress(Def.getOperand(Op).getReg()))
          Gain += frequency(Def.getOperand(Op + 1).getMBB());

    double DataUses = 0;
    for (const MachineOperand &Use : MRI->use_nodbg_operands(Reg)) {
      const MachineInstr &User = *Use.getParent();
      if (!canUseAddress(Use))
        DataUses += frequency(User);
      else if (User.isCopy() && isAddress(User.getOperand(0).getReg()))
        Gain += frequency(User);
      else if (User.isPHI() && isAddress(User.getOperand(0).getReg()))
        Gain += frequency(User.getOperand(Use.getOperandNo() + 1).getMBB());
    }
    if (!DataDef && DataUses > 0)
      Gain -= frequency(Def);
  }
  return Gain;
}

void TriCoreAddressRegisters::convertDef(MachineInstr &Def) {
  MachineBasicBlock &MBB = *Def.getParent();
  const DebugLoc &DL = Def.getDebugLoc();
  auto RemoveStatus = [&] {
    for (unsigned Op = Def.getNumOperands();
         Op-- > Def.getNumExplicitOperands();)
      if (Def.getOperand(Op).isReg() && Def.getOperand(Op).isImplicit())
        Def.removeOperand(Op);
  };
  // Base + (index << Shift), in place of the instruction.
  auto AddIndex = [&](unsigned BaseOp, Register Index, unsigned Shift) {
    BuildMI(MBB, Def, DL, TII->get(TriCore::ADDSC_A_RR),
            Def.getOperand(0).getReg())
        .addReg(Def.getOperand(BaseOp).getReg())
        .addReg(Index)
        .addImm(Shift);
    Def.eraseFromParent();
  };

  switch (Def.getOpcode()) {
  case TriCore::LD_W_BOL:
    Def.setDesc(TII->get(TriCore::LD_A_BOL));
    return;
  case TriCore::MOVH_RLC:
    Def.setDesc(TII->get(TriCore::MOVH_A_RLC));
    return;
  case TriCore::MOV_RLC_Di:
    Def.setDesc(TII->get(TriCore::MOV_A_SRC));
    return;
  case TriCore::ADD_RC:
  case TriCore::ADDI_RLC:
    RemoveStatus();
    Def.setDesc(TII->get(TriCore::LEA_BOL));
    return;
  case TriCore::ADD_RR: {
    unsigned BaseOp = getPointerOperand(Def);
    assert(BaseOp && "the base is known before the conversion starts");
    Register Index = Def.getOperand(3 - BaseOp).getReg();
    MRI->clearKillFlags(Index);
    const MachineInstr *Shift = MRI->getVRegDef(Index);
    if (Shift && Shift->getOpcode() == TriCore::SH_RC &&
        !Shift->getOperand(1).getSubReg() &&
        Shift->getOperand(2).getImm() > 0 &&
        Shift->getOperand(2).getImm() <= 3) {
      MRI->clearKillFlags(Shift->getOperand(1).getReg());
      return AddIndex(BaseOp, Shift->getOperand(1).getReg(),
                      Shift->getOperand(2).getImm());
    }
    return AddIndex(BaseOp, Index, 0);
  }
  case TriCore::MADD_RCR_DDDi:
  case TriCore::MADD_RRR2_DDDD: {
    bool IsConstant = Def.getOpcode() == TriCore::MADD_RCR_DDDi;
    Register Product = MRI->createVirtualRegister(&TriCore::DRRegClass);
    MachineInstr &Mul = *BuildMI(MBB, Def, DL,
                                 TII->get(IsConstant ? TriCore::MUL_RC_DDi
                                                     : TriCore::MUL_RR2_DDD),
                                 Product)
                             .add(Def.getOperand(2))
                             .add(Def.getOperand(3));
    for (MachineOperand &MO : Mul.implicit_operands())
      if (MO.isReg() && MO.isDef())
        MO.setIsDead();
    return AddIndex(1, Product, 0);
  }
  }
}

void TriCoreAddressRegisters::convertUse(MachineInstr &User) {
  // Remove the constant 0 from a comparison.
  auto TestZero = [&](unsigned Opcode, unsigned ZeroOp) {
    User.removeOperand(ZeroOp);
    User.setDesc(TII->get(Opcode));
  };
  switch (User.getOpcode()) {
  case TriCore::ST_W_BOL:
    return User.setDesc(TII->get(TriCore::ST_A_BOL));
  case TriCore::JEQ_BRC:
    return TestZero(TriCore::JZ_A_BRR, 1);
  case TriCore::JNE_BRC:
    return TestZero(TriCore::JNZ_A_BRR, 1);
  case TriCore::EQ_RC:
    return TestZero(TriCore::EQZ_A_RR, 2);
  case TriCore::NE_RC:
    return TestZero(TriCore::NEZ_A_RR, 2);
  case TriCore::JEQ_BRR:
    return User.setDesc(TII->get(TriCore::JEQ_A_BRR));
  case TriCore::JNE_BRR:
    return User.setDesc(TII->get(TriCore::JNE_A_BRR));
  case TriCore::EQ_RR:
    return User.setDesc(TII->get(TriCore::EQ_A_RR));
  case TriCore::NE_RR:
    return User.setDesc(TII->get(TriCore::NE_A_RR));
  }
}

void TriCoreAddressRegisters::convert(ArrayRef<Register> Group) {
  // Decide everything before the first change, because the answers depend on
  // the register classes.
  SmallVector<MachineInstr *, 16> Defs;
  SmallSetVector<MachineInstr *, 16> Users;
  SmallVector<std::pair<Register, bool>, 16> DataRegs;
  DenseMap<Register, SmallVector<MachineOperand *, 4>> DataUses;
  for (Register Reg : Group) {
    MachineInstr &Def = *MRI->getVRegDef(Reg);
    bool DataDef = !canDefineAddress(Def);
    if (!DataDef)
      Defs.push_back(&Def);
    for (MachineOperand &Use : MRI->use_nodbg_operands(Reg)) {
      if (canUseAddress(Use))
        Users.insert(Use.getParent());
      else
        DataUses[Reg].push_back(&Use);
    }
    if (DataDef || DataUses.contains(Reg))
      DataRegs.emplace_back(Reg, DataDef);
  }

  for (auto [Reg, DataDef] : DataRegs) {
    MachineInstr &Def = *MRI->getVRegDef(Reg);
    MachineBasicBlock &MBB = *Def.getParent();
    auto After = Def.isPHI() ? MBB.getFirstNonPHI()
                             : std::next(MachineBasicBlock::iterator(Def));
    Register Data = MRI->createVirtualRegister(&TriCore::DRRegClass);
    for (MachineOperand *Use : DataUses.lookup(Reg))
      Use->setReg(Data);
    if (DataDef)
      Def.getOperand(Def.findRegisterDefOperandIdx(Reg, /*TRI=*/nullptr))
          .setReg(Data);
    BuildMI(MBB, After, Def.getDebugLoc(), TII->get(TargetOpcode::COPY),
            DataDef ? Reg : Data)
        .addReg(DataDef ? Data : Reg);
  }
  for (MachineInstr *Def : Defs) {
    Users.remove(Def);
    convertDef(*Def);
  }
  for (MachineInstr *User : Users)
    convertUse(*User);
  for (Register Reg : Group) {
    MRI->setRegClass(Reg, &TriCore::ARRegClass);
    MRI->clearKillFlags(Reg);
  }
}

bool TriCoreAddressRegisters::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  MRI = &MF.getRegInfo();
  TII = MF.getSubtarget().getInstrInfo();
  MBFI = &getAnalysis<MachineBlockFrequencyInfoWrapperPass>().getMBFI();

  findAddBases(MF);

  EquivalenceClasses<Register> Classes;
  SmallVector<Register, 64> Regs;
  for (unsigned I = 0, E = MRI->getNumVirtRegs(); I != E; ++I) {
    Register Reg = Register::index2VirtReg(I);
    if (!MRI->getRegClassOrNull(Reg) || !isData(Reg))
      continue;
    const MachineInstr *Def = MRI->getVRegDef(Reg);
    // A copy cannot follow a terminator, and INLINEASM_BR is one.
    if (!Def || Def->isTerminator() || Def->getNumExplicitDefs() == 0 ||
        any_of(Def->all_defs(), [&](const MachineOperand &MO) {
          return MO.getReg() == Reg && (MO.getSubReg() || MO.isEarlyClobber());
        }))
      continue;
    Regs.push_back(Reg);
    Classes.insert(Reg);
  }
  auto Join = [&](Register A, Register B) {
    if (Classes.contains(A) && Classes.contains(B))
      Classes.unionSets(A, B);
  };
  // Registers that have to change together.
  SmallDenseSet<Register> Excluded;
  for (Register Reg : Regs) {
    MachineInstr &Def = *MRI->getVRegDef(Reg);
    if (canDefineAddress(Def)) {
      if (Def.isPHI()) {
        for (unsigned Op = 1, E = Def.getNumOperands(); Op != E; Op += 2) {
          Register Source = Def.getOperand(Op).getReg();
          if ((!Classes.contains(Source) && !isAddress(Source)) ||
              Def.getOperand(Op).getSubReg())
            Excluded.insert(Reg);
          Join(Reg, Source);
        }
      } else if (Def.isCopy() && isData(Def.getOperand(1).getReg())) {
        if (!Classes.contains(Def.getOperand(1).getReg()))
          Excluded.insert(Reg);
        Join(Reg, Def.getOperand(1).getReg());
      } else if (unsigned Op = getPointerOperand(Def)) {
        if (!Classes.contains(Def.getOperand(Op).getReg()))
          Excluded.insert(Reg);
        Join(Reg, Def.getOperand(Op).getReg());
      }
    }
    for (MachineOperand &Use : MRI->use_nodbg_operands(Reg)) {
      MachineInstr &User = *Use.getParent();
      switch (User.getOpcode()) {
      case TriCore::PHI:
        if (!Classes.contains(User.getOperand(0).getReg()) &&
            !isAddress(User.getOperand(0).getReg()))
          Excluded.insert(Reg);
        break;
      case TriCore::JEQ_BRR:
      case TriCore::JNE_BRR:
        if (!Classes.contains(User.getOperand(0).getReg()) ||
            !Classes.contains(User.getOperand(1).getReg()))
          Excluded.insert(Reg);
        Join(User.getOperand(0).getReg(), User.getOperand(1).getReg());
        break;
      case TriCore::EQ_RR:
      case TriCore::NE_RR:
        if (!Classes.contains(User.getOperand(1).getReg()) ||
            !Classes.contains(User.getOperand(2).getReg()))
          Excluded.insert(Reg);
        Join(User.getOperand(1).getReg(), User.getOperand(2).getReg());
        break;
      }
    }
  }

  MapVector<Register, SmallVector<Register, 8>> Groups;
  for (Register Reg : Regs)
    Groups[Classes.getLeaderValue(Reg)].push_back(Reg);
  SmallVector<ArrayRef<Register>, 8> Selected;
  for (const auto &[Leader, Group] : Groups)
    if (none_of(Group, [&](Register Reg) { return Excluded.contains(Reg); }) &&
        getGain(Group) > 0)
      Selected.push_back(Group);
  for (ArrayRef<Register> Group : Selected)
    convert(Group);
  NumGroups += Selected.size();
  return !Selected.empty();
}
