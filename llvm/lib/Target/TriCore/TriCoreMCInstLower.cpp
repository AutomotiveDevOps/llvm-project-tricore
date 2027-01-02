//===-- TriCoreMCInstLower.cpp - TriCore instruction emission -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation";
// TC-CG-009, TC-CG-014.
//
// The code generator works with 32-bit encodings. Here the pseudo instructions
// become real ones, and an instruction gets its 16-bit encoding when there is
// one for the same registers and immediate. The assembler makes the same choice
// for the text. Short branches are always taken, because the assembler makes
// them longer when the target is out of reach.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreFixupKinds.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstBuilder.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

static MCOperand lowerSymbol(const MachineOperand &MO, const MCSymbol *Symbol,
                             AsmPrinter &AP) {
  MCContext &Ctx = AP.OutContext;
  const MCExpr *Expr = MCSymbolRefExpr::create(Symbol, Ctx);
  if (!MO.isMBB() && !MO.isJTI() && MO.getOffset())
    Expr = MCBinaryExpr::createAdd(
        Expr, MCConstantExpr::create(MO.getOffset(), Ctx), Ctx);
  switch (MO.getTargetFlags()) {
  case TriCoreII::MO_HI:
    Expr = MCSpecifierExpr::create(Expr, TriCore::S_HI, Ctx);
    break;
  case TriCoreII::MO_LO:
    Expr = MCSpecifierExpr::create(Expr, TriCore::S_LO, Ctx);
    break;
  }
  return MCOperand::createExpr(Expr);
}

static MCOperand lowerOperand(const MachineOperand &MO, AsmPrinter &AP) {
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    return MO.isImplicit() ? MCOperand() : MCOperand::createReg(MO.getReg());
  case MachineOperand::MO_Immediate:
    return MCOperand::createImm(MO.getImm());
  case MachineOperand::MO_RegisterMask:
    return MCOperand();
  case MachineOperand::MO_MachineBasicBlock:
    return lowerSymbol(MO, MO.getMBB()->getSymbol(), AP);
  case MachineOperand::MO_GlobalAddress:
    return lowerSymbol(MO, AP.getSymbol(MO.getGlobal()), AP);
  case MachineOperand::MO_ExternalSymbol:
    return lowerSymbol(MO, AP.GetExternalSymbolSymbol(MO.getSymbolName()), AP);
  case MachineOperand::MO_BlockAddress:
    return lowerSymbol(MO, AP.GetBlockAddressSymbol(MO.getBlockAddress()), AP);
  case MachineOperand::MO_JumpTableIndex:
    return lowerSymbol(MO, AP.GetJTISymbol(MO.getIndex()), AP);
  case MachineOperand::MO_ConstantPoolIndex:
    return lowerSymbol(MO, AP.GetCPISymbol(MO.getIndex()), AP);
  default:
    llvm_unreachable("unexpected operand");
  }
}

//===----------------------------------------------------------------------===//
// 16-bit encodings
//===----------------------------------------------------------------------===//

namespace {

// The short forms of a load or a store. Forms that do not exist are 0.
struct ShortAccess {
  unsigned NoOffset;     // [b]
  unsigned ImplicitBase; // [%a15]offset
  unsigned ImplicitData; // %d15 or %a15 with [b]offset
  unsigned Stack;        // %d15 or %a15 with [%sp]offset
  unsigned Scale;
  MCRegister Data;
};

} // namespace

static ShortAccess getShortAccess(unsigned Opcode) {
  using namespace TriCore;
  switch (Opcode) {
  case LD_W_BOL:
    return {LD_W_SLR, LD_W_SLRO, LD_W_SRO, LD_W_SC, 4, D15};
  case LD_A_BOL:
    return {LD_A_SLR, LD_A_SLRO, LD_A_SRO, LD_A_SC, 4, A15};
  case LD_BU_BOL:
    return {LD_BU_SLR, LD_BU_SLRO, LD_BU_SRO, 0, 1, D15};
  case LD_H_BOL:
    return {LD_H_SLR, LD_H_SLRO, LD_H_SRO, 0, 2, D15};
  case ST_W_BOL:
    return {ST_W_SSR, ST_W_SSRO, ST_W_SRO, ST_W_SC, 4, D15};
  case ST_A_BOL:
    return {ST_A_SSR, ST_A_SSRO, ST_A_SRO, ST_A_SC, 4, A15};
  case ST_B_BOL:
    return {ST_B_SSR, ST_B_SSRO, ST_B_SRO, 0, 1, D15};
  case ST_H_BOL:
    return {ST_H_SSR, ST_H_SSRO, ST_H_SRO, 0, 2, D15};
  }
  return {};
}

static bool shortenAccess(MCInst &Inst) {
  ShortAccess Short = getShortAccess(Inst.getOpcode());
  if (!Short.Scale)
    return false;
  // A load has the data first, and a store has it last.
  bool IsLoad = Inst.getOperand(1).isReg();
  MCOperand Data = Inst.getOperand(IsLoad ? 0 : 2);
  MCOperand Base = Inst.getOperand(IsLoad ? 1 : 0);
  MCOperand Offset = Inst.getOperand(IsLoad ? 2 : 1);
  if (!Offset.isImm())
    return false;
  int64_t Imm = Offset.getImm();
  auto Fits = [&](unsigned Width) {
    return Imm >= 0 && Imm % Short.Scale == 0 &&
           isUIntN(Width, Imm / Short.Scale);
  };

  MCInst New;
  if (!Imm) {
    New.setOpcode(Short.NoOffset);
    New.addOperand(IsLoad ? Data : Base);
    New.addOperand(IsLoad ? Base : Data);
  } else if (Short.Stack && Data.getReg() == Short.Data &&
             Base.getReg() == TriCore::A10 && Fits(8)) {
    New.setOpcode(Short.Stack);
    New.addOperand(Offset);
  } else if (Fits(4) && (IsLoad ? Data.getReg() == Short.Data
                                : Base.getReg() != TriCore::A15 &&
                                      Data.getReg() == Short.Data)) {
    // When both registers have a short form, the assembler takes this one for a
    // load and the next one for a store.
    New.setOpcode(Short.ImplicitData);
    New.addOperand(Base);
    New.addOperand(Offset);
  } else if (Fits(4) && Base.getReg() == TriCore::A15) {
    New.setOpcode(Short.ImplicitBase);
    New.addOperand(IsLoad ? Data : Offset);
    New.addOperand(IsLoad ? Offset : Data);
  } else {
    return false;
  }
  Inst = New;
  return true;
}

// A load or store that advances the pointer by its own size.
//
// Plans: 13@plans/20270101_223954_array-loops-post-increment.md
static bool shortenPostIncrement(MCInst &Inst) {
  using namespace TriCore;
  unsigned Short, Size;
  switch (Inst.getOpcode()) {
  case LD_W_BO_POST:
    std::tie(Short, Size) = std::pair(LD_W_SLR_POST, 4);
    break;
  case LD_H_BO_POST:
    std::tie(Short, Size) = std::pair(LD_H_SLR_POST, 2);
    break;
  case LD_BU_BO_POST:
    std::tie(Short, Size) = std::pair(LD_BU_SLR_POST, 1);
    break;
  case ST_W_BO_POST:
    std::tie(Short, Size) = std::pair(ST_W_SSR_POST, 4);
    break;
  case ST_H_BO_POST:
    std::tie(Short, Size) = std::pair(ST_H_SSR_POST, 2);
    break;
  case ST_B_BO_POST:
    std::tie(Short, Size) = std::pair(ST_B_SSR_POST, 1);
    break;
  default:
    return false;
  }
  // A load has the step last, and a store has the data behind it.
  unsigned Step = Inst.getOperand(3).isImm() ? 3 : 2;
  if (Inst.getOperand(Step).getImm() != Size)
    return false;
  Inst.erase(Inst.begin() + Step);
  Inst.setOpcode(Short);
  return true;
}

// The assembler takes the form with a 10-bit offset when the offset fits. It is
// as long as the one with a 16-bit offset.
static unsigned getShortOffsetForm(unsigned Opcode) {
  switch (Opcode) {
#define FORM(NAME)                                                             \
  case TriCore::NAME##_BOL:                                                    \
    return TriCore::NAME##_BO;
    FORM(LD_W)
    FORM(LD_A)
    FORM(LD_B)
    FORM(LD_BU)
    FORM(LD_H)
    FORM(LD_HU)
    FORM(ST_W)
    FORM(ST_A)
    FORM(ST_B)
    FORM(ST_H)
    FORM(LEA)
#undef FORM
  }
  return 0;
}

static void shorten(MCInst &Inst) {
  using namespace TriCore;
  auto Reg = [&](unsigned Op) { return Inst.getOperand(Op).getReg(); };
  auto IsImm = [&](unsigned Op) { return Inst.getOperand(Op).isImm(); };
  auto Imm = [&](unsigned Op) { return Inst.getOperand(Op).getImm(); };
  // Replace the instruction. The list holds operand numbers of the old one.
  auto Replace = [&](unsigned Opcode, std::initializer_list<unsigned> Ops) {
    MCInst New;
    New.setOpcode(Opcode);
    for (unsigned Op : Ops)
      New.addOperand(Inst.getOperand(Op));
    Inst = New;
  };

  // c = a op b, where c and one source are the same register.
  auto TwoAddress = [&](unsigned Opcode, bool Commutes) {
    if (Reg(0) == Reg(1))
      Replace(Opcode, {0, 1, 2});
    else if (Commutes && Reg(0) == Reg(2))
      Replace(Opcode, {0, 2, 1});
    else
      return false;
    return true;
  };

  if (shortenAccess(Inst) || shortenPostIncrement(Inst))
    return;
  if (unsigned Opcode = getShortOffsetForm(Inst.getOpcode())) {
    const MCOperand &Offset =
        Inst.getOperand(Inst.getOperand(1).isReg() ? 2 : 1);
    if (Inst.getOpcode() == LEA_BOL && IsImm(2) && !Imm(2))
      return Replace(MOV_AA_SRR, {0, 1});
    if (Inst.getOpcode() == LEA_BOL && IsImm(2) && Reg(0) == Reg(1) &&
        isInt<4>(Imm(2)))
      return Replace(ADD_A_SRC, {0, 1, 2});
    if (Offset.isImm() && isInt<10>(Offset.getImm()))
      Inst.setOpcode(Opcode);
    return;
  }

  switch (Inst.getOpcode()) {
  case ADD_RR:
    if (TwoAddress(ADD_SRR_DD, true))
      return;
    if (Reg(0) == D15)
      return Replace(ADD_SRR_D15DD, {1, 2});
    if (Reg(1) == D15)
      return Replace(ADD_SRR_DD15D, {0, 2});
    if (Reg(2) == D15)
      return Replace(ADD_SRR_DD15D, {0, 1});
    return;
  case SUB_RR:
    if (TwoAddress(SUB_SRR_DD, false))
      return;
    if (Reg(0) == D15)
      return Replace(SUB_SRR_D15DD, {1, 2});
    if (Reg(1) == D15)
      return Replace(SUB_SRR_DD15D, {0, 2});
    return;
  case AND_RR:
    TwoAddress(AND_SRR, true);
    return;
  case OR_RR:
    TwoAddress(OR_SRR, true);
    return;
  case XOR_RR:
    TwoAddress(XOR_SRR, true);
    return;
  case MUL_RR2_DDD:
    TwoAddress(MUL_SRR, true);
    return;
  case ADD_RC:
    if (!isInt<4>(Imm(2)))
      return;
    if (Reg(0) == Reg(1))
      return Replace(ADD_SRC_Di, {0, 1, 2});
    if (Reg(0) == D15)
      return Replace(ADD_SRC_D15Di, {1, 2});
    if (Reg(1) == D15)
      return Replace(ADD_SRC_DD15i, {0, 2});
    return;
  case AND_RC:
  case OR_RC:
    if (Reg(0) == D15 && Reg(1) == D15 && isUInt<8>(Imm(2)))
      Replace(Inst.getOpcode() == AND_RC ? AND_SC : OR_SC, {2});
    return;
  case RSUB_RC:
    if (Reg(0) == Reg(1) && !Imm(2))
      Replace(RSUB_SR, {0, 1});
    return;
  case NOR_RC:
    if (Reg(0) == Reg(1) && !Imm(2))
      Replace(NOT_SR, {0, 1});
    return;
  case SH_RC:
  case SHA_RC:
    if (Reg(0) == Reg(1) && isInt<4>(Imm(2)))
      Replace(Inst.getOpcode() == SH_RC ? SH_SRC : SHA_SRC, {0, 1, 2});
    return;
  case EQ_RR:
  case LT_RR:
    if (Reg(0) == D15)
      Replace(Inst.getOpcode() == EQ_RR ? EQ_SRR : LT_SRR, {1, 2});
    return;
  case EQ_RC:
  case LT_RC:
    if (Reg(0) == D15 && isInt<4>(Imm(2)))
      Replace(Inst.getOpcode() == EQ_RC ? EQ_SRC : LT_SRC, {1, 2});
    return;
  case MOV_RR_DD:
    return Replace(MOV_SRR, {0, 1});
  case MOV_AA_RR:
    return Replace(MOV_AA_SRR, {0, 1});
  case MOV_A_RR:
    return Replace(MOV_A_SRR, {0, 1});
  case MOV_D_RR:
    return Replace(MOV_D_SRR, {0, 1});
  case MOV_RLC_Di:
    if (!IsImm(1))
      return;
    if (Reg(0) == D15 && isUInt<8>(Imm(1)))
      return Replace(MOV_SC, {1});
    if (isInt<4>(Imm(1)))
      return Replace(MOV_SRC_Di, {0, 1});
    return;
  case ADDSC_A_RR:
    if (Reg(2) == D15)
      Replace(ADDSC_A_SRRS, {0, 1, 3});
    return;
  case RET_SYS:
    return Replace(RET_SR, {});
  case RFE_SYS:
    return Replace(RFE_SR, {});
  case JI_RR:
    return Replace(JI_SR, {0});
  case J_B:
    return Replace(J_SB, {0});
  case CALL_B:
    return Replace(CALL_SB, {0});
  case JEQ_BRR:
  case JNE_BRR: {
    unsigned Opcode =
        Inst.getOpcode() == JEQ_BRR ? JEQ_SBR_D15Di : JNE_SBR_D15Di;
    if (Reg(0) == D15)
      return Replace(Opcode, {1, 2});
    if (Reg(1) == D15)
      return Replace(Opcode, {0, 2});
    return;
  }
  case JEQ_BRC:
  case JNE_BRC: {
    bool IsEqual = Inst.getOpcode() == JEQ_BRC;
    if (!Imm(1) && Reg(0) == D15)
      return Replace(IsEqual ? JZ_SB : JNZ_SB, {2});
    if (!Imm(1))
      return Replace(IsEqual ? JZ_SBR : JNZ_SBR, {0, 2});
    if (Reg(0) == D15)
      return Replace(IsEqual ? JEQ_SBC_D15ii : JNE_SBC_D15ii, {1, 2});
    return;
  }
  case JGE_BRC:
    if (!Imm(1))
      return Replace(JGEZ_SBR, {0, 2});
    if (Imm(1) == 1)
      return Replace(JGTZ_SBR, {0, 2});
    return;
  case JLT_BRC:
    if (!Imm(1))
      return Replace(JLTZ_SBR, {0, 2});
    if (Imm(1) == 1)
      return Replace(JLEZ_SBR, {0, 2});
    return;
  case JZ_A_BRR:
    return Replace(JZ_A_SBR, {0, 1});
  case JNZ_A_BRR:
    return Replace(JNZ_A_SBR, {0, 1});
  case JZ_T_BRN:
  case JNZ_T_BRN:
    if (Reg(0) == D15 && isUInt<4>(Imm(1)))
      Replace(Inst.getOpcode() == JZ_T_BRN ? JZ_T_SBRN : JNZ_T_SBRN, {1, 2});
    return;
  }
}

void llvm::lowerTriCoreInstruction(const MachineInstr &MI, MCInst &Out,
                                   AsmPrinter &AP) {
  switch (MI.getOpcode()) {
  case TriCore::PseudoCALL:
    Out.setOpcode(TriCore::CALL_B);
    Out.addOperand(lowerOperand(MI.getOperand(0), AP));
    break;
  case TriCore::PseudoCALLI:
    Out.setOpcode(TriCore::CALLI_RR);
    Out.addOperand(lowerOperand(MI.getOperand(0), AP));
    break;
  case TriCore::PseudoRET:
    Out.setOpcode(TriCore::RET_SYS);
    break;
  default:
    Out.setOpcode(MI.getOpcode());
    for (const MachineOperand &MO : MI.operands())
      if (MCOperand Op = lowerOperand(MO, AP); Op.isValid())
        Out.addOperand(Op);
  }
  shorten(Out);
}
