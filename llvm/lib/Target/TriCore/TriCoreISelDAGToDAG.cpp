//===-- TriCoreISelDAGToDAG.cpp - TriCore instruction selection -----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation"; TC-CG-002.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreSubtarget.h"
#include "TriCoreTargetMachine.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/IR/IntrinsicsTriCore.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-isel"
#define PASS_NAME "TriCore DAG->DAG Pattern Instruction Selection"

namespace {

class TriCoreDAGToDAGISel : public SelectionDAGISel {
public:
  TriCoreDAGToDAGISel(TriCoreTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    Subtarget = &MF.getSubtarget<TriCoreSubtarget>();
    return SelectionDAGISel::runOnMachineFunction(MF);
  }
  void Select(SDNode *N) override;
  bool SelectInlineAsmMemoryOperand(const SDValue &Op,
                                    InlineAsm::ConstraintCode Constraint,
                                    std::vector<SDValue> &OutOps) override;

private:
  const TriCoreSubtarget *Subtarget = nullptr;

  bool selectFrameAddr(SDValue N, SDValue &Base, SDValue &Offset);
  bool selectAddr(SDValue N, SDValue &Base, SDValue &Offset);
  SDValue selectBase(SDValue N);
  void selectPair(SDNode *N, unsigned Opcode);
  bool selectBitField(SDNode *N);
  bool selectSignedBitField(SDNode *N);
  bool selectInsert(SDNode *N);
  void selectMAC64(SDNode *N, unsigned Opcode);
  void selectConstantFP(SDNode *N);
  void selectPostIncrement(SDNode *N);
  void selectAtomic(SDNode *N, unsigned Opcode, SDValue Value, SDValue Other);
  SDValue getPair(SDValue Even, SDValue Odd, const SDLoc &DL);

  SDValue getImm(int64_t Value, const SDLoc &DL) {
    return CurDAG->getSignedTargetConstant(Value, DL, MVT::i32);
  }

#include "TriCoreGenDAGISel.inc"
};

class TriCoreDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;
  TriCoreDAGToDAGISelLegacy(TriCoreTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(
            ID, std::make_unique<TriCoreDAGToDAGISel>(TM, OptLevel)) {}
};

} // namespace

char TriCoreDAGToDAGISelLegacy::ID = 0;

INITIALIZE_PASS(TriCoreDAGToDAGISelLegacy, DEBUG_TYPE, PASS_NAME, false, false)

FunctionPass *llvm::createTriCoreISelDag(TriCoreTargetMachine &TM,
                                         CodeGenOptLevel OptLevel) {
  return new TriCoreDAGToDAGISelLegacy(TM, OptLevel);
}

bool TriCoreDAGToDAGISel::selectFrameAddr(SDValue N, SDValue &Base,
                                          SDValue &Offset) {
  int64_t Imm = 0;
  SDValue Object = N;
  if (CurDAG->isBaseWithConstantOffset(N)) {
    Object = N.getOperand(0);
    Imm = cast<ConstantSDNode>(N.getOperand(1))->getSExtValue();
  }
  auto *FI = dyn_cast<FrameIndexSDNode>(Object);
  if (!FI || !isInt<16>(Imm))
    return false;
  Base = CurDAG->getTargetFrameIndex(FI->getIndex(), MVT::i32);
  Offset = getImm(Imm, SDLoc(N));
  return true;
}

// ADDSC.A adds a scaled index to an address.
SDValue TriCoreDAGToDAGISel::selectBase(SDValue N) {
  if (N.getOpcode() != ISD::ADD || !N.hasOneUse() ||
      isa<ConstantSDNode>(N.getOperand(1)))
    return N;
  auto GetScale = [](SDValue V) -> unsigned {
    if (V.getOpcode() != ISD::SHL || !V.hasOneUse())
      return 0;
    auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1));
    return C && C->getZExtValue() <= 3 ? C->getZExtValue() : 0;
  };
  SDValue Base = N.getOperand(0), Index = N.getOperand(1);
  if (Base.getOpcode() == TriCoreISD::LO || Index.getOpcode() == TriCoreISD::LO)
    return N;
  // The address of a symbol is a base. A value that is shifted is an index.
  auto IsSymbol = [](SDValue V) {
    return V.getOpcode() == ISD::ADD &&
           V.getOperand(1).getOpcode() == TriCoreISD::LO;
  };
  if (GetScale(Base) ||
      (IsSymbol(Index) && !IsSymbol(Base) && !GetScale(Index)))
    std::swap(Base, Index);
  unsigned Scale = GetScale(Index);
  if (Scale)
    Index = Index.getOperand(0);
  SDLoc DL(N);
  return SDValue(CurDAG->getMachineNode(TriCore::ADDSC_A_RR, DL, MVT::i32, Base,
                                        Index, getImm(Scale, DL)),
                 0);
}

bool TriCoreDAGToDAGISel::selectAddr(SDValue N, SDValue &Base,
                                     SDValue &Offset) {
  if (selectFrameAddr(N, Base, Offset))
    return true;

  SDLoc DL(N);
  // The lower part of a symbol address fits into the access.
  if (N.getOpcode() == ISD::ADD &&
      N.getOperand(1).getOpcode() == TriCoreISD::LO) {
    Base = N.getOperand(0);
    Offset = N.getOperand(1).getOperand(0);
    return true;
  }
  // A fixed address, such as a peripheral register.
  if (auto *C = dyn_cast<ConstantSDNode>(N)) {
    uint32_t Value = C->getZExtValue();
    Base = SDValue(CurDAG->getMachineNode(
                       TriCore::MOVH_A_RLC, DL, MVT::i32,
                       CurDAG->getTargetConstant((Value + 0x8000) >> 16, DL,
                                                 MVT::i32)),
                   0);
    Offset = getImm(SignExtend64<16>(Value), DL);
    return true;
  }
  if (CurDAG->isBaseWithConstantOffset(N)) {
    int64_t Imm = cast<ConstantSDNode>(N.getOperand(1))->getSExtValue();
    if (isInt<16>(Imm)) {
      Base = selectBase(N.getOperand(0));
      Offset = getImm(Imm, DL);
      return true;
    }
  }
  Base = selectBase(N);
  Offset = getImm(0, DL);
  return true;
}

bool TriCoreDAGToDAGISel::SelectInlineAsmMemoryOperand(
    const SDValue &Op, InlineAsm::ConstraintCode Constraint,
    std::vector<SDValue> &OutOps) {
  if (Constraint != InlineAsm::ConstraintCode::m &&
      Constraint != InlineAsm::ConstraintCode::o)
    return true;
  SDValue Base, Offset;
  // The text may use an instruction with a 10-bit offset.
  if (!selectFrameAddr(Op, Base, Offset)) {
    Base = Op;
    Offset = getImm(0, SDLoc(Op));
  }
  // Base registers of memory operands are address registers.
  if (!isa<FrameIndexSDNode>(Base)) {
    SDLoc DL(Op);
    SDValue RC =
        CurDAG->getTargetConstant(TriCore::ARRegClassID, DL, MVT::i32);
    Base = SDValue(CurDAG->getMachineNode(TargetOpcode::COPY_TO_REGCLASS, DL,
                                          MVT::i32, Base, RC),
                   0);
  }
  OutOps.push_back(Base);
  OutOps.push_back(Offset);
  return false;
}

// Select an operation whose two results are the words of a register pair.
void TriCoreDAGToDAGISel::selectPair(SDNode *N, unsigned Opcode) {
  SDLoc DL(N);
  SDNode *Pair = CurDAG->getMachineNode(Opcode, DL, MVT::Untyped,
                                        N->getOperand(0), N->getOperand(1));
  for (auto [Result, Sub] : {std::pair(0u, TriCore::sub_even),
                             std::pair(1u, TriCore::sub_odd)})
    if (N->hasAnyUseOfValue(Result))
      ReplaceUses(SDValue(N, Result),
                  CurDAG->getTargetExtractSubreg(Sub, DL, MVT::i32,
                                                 SDValue(Pair, 0)));
  CurDAG->RemoveDeadNode(N);
}

// EXTR.U takes a field that starts at any bit.
bool TriCoreDAGToDAGISel::selectBitField(SDNode *N) {
  auto *Mask = dyn_cast<ConstantSDNode>(N->getOperand(1));
  if (!Mask || !isMask_32(Mask->getZExtValue()))
    return false;
  unsigned Width = llvm::countr_one(uint32_t(Mask->getZExtValue()));
  SDValue Value = N->getOperand(0);
  unsigned Pos = 0;
  if (Value.getOpcode() == ISD::SRL && Value.hasOneUse())
    if (auto *C = dyn_cast<ConstantSDNode>(Value.getOperand(1)))
      if (C->getZExtValue() + Width <= 32) {
        Pos = C->getZExtValue();
        Value = Value.getOperand(0);
      }
  // AND with a 9-bit constant is as good and has a 16-bit encoding.
  if (!Pos && Width <= 9)
    return false;
  SDLoc DL(N);
  CurDAG->SelectNodeTo(N, TriCore::EXTR_U_RRPW, MVT::i32, Value,
                       getImm(Pos, DL), getImm(Width, DL));
  return true;
}

// EXTR takes a signed field: a shift to the left, and a longer one to the right.
bool TriCoreDAGToDAGISel::selectSignedBitField(SDNode *N) {
  SDValue Value = N->getOperand(0);
  unsigned Pos, Width;
  if (N->getOpcode() == ISD::SIGN_EXTEND_INREG) {
    auto *Shift = Value.getOpcode() == ISD::SRL || Value.getOpcode() == ISD::SRA
                      ? dyn_cast<ConstantSDNode>(Value.getOperand(1))
                      : nullptr;
    Width = cast<VTSDNode>(N->getOperand(1))->getVT().getSizeInBits();
    if (!Shift || Shift->getZExtValue() + Width > 32)
      return false;
    Pos = Shift->getZExtValue();
  } else {
    auto *Right = dyn_cast<ConstantSDNode>(N->getOperand(1));
    auto *Left = Value.getOpcode() == ISD::SHL
                     ? dyn_cast<ConstantSDNode>(Value.getOperand(1))
                     : nullptr;
    if (!Right || !Left || Right->getZExtValue() > 31 ||
        Left->getZExtValue() > Right->getZExtValue())
      return false;
    Pos = Right->getZExtValue() - Left->getZExtValue();
    Width = 32 - Right->getZExtValue();
  }
  SDLoc DL(N);
  CurDAG->SelectNodeTo(N, TriCore::EXTR_RRPW, MVT::i32, Value.getOperand(0),
                       getImm(Pos, DL), getImm(Width, DL));
  return true;
}

// INSERT replaces a field: (word & ~mask) | field, where the field has no other
// bits.
bool TriCoreDAGToDAGISel::selectInsert(SDNode *N) {
  for (unsigned I : {0, 1}) {
    SDValue Word = N->getOperand(I), Field = N->getOperand(1 - I);
    if (Word.getOpcode() != ISD::AND)
      continue;
    auto *Keep = dyn_cast<ConstantSDNode>(Word.getOperand(1));
    unsigned Pos, Width;
    if (!Keep || !isShiftedMask_32(~uint32_t(Keep->getZExtValue()), Pos, Width))
      continue;
    uint32_t Mask = ~uint32_t(Keep->getZExtValue());
    if (!CurDAG->MaskedValueIsZero(Field, APInt(32, ~Mask)))
      continue;

    SDLoc DL(N);
    SDValue Ops[] = {Word.getOperand(0), SDValue(), getImm(Pos, DL),
                     getImm(Width, DL)};
    if (auto *C = dyn_cast<ConstantSDNode>(Field)) {
      if (C->getZExtValue() >> Pos > 15)
        continue;
      Ops[1] = getImm(C->getZExtValue() >> Pos, DL);
      CurDAG->SelectNodeTo(N, TriCore::INSERT_RCPW, MVT::i32, Ops);
      return true;
    }

    // INSERT ignores the other bits, so a mask on the field is not needed.
    auto SkipMask = [](SDValue V, uint32_t Needed) {
      if (V.getOpcode() == ISD::AND)
        if (auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1)))
          if ((C->getZExtValue() & Needed) == Needed)
            return V.getOperand(0);
      return V;
    };
    Field = SkipMask(Field, Mask);
    if (Pos) {
      auto *Shift = Field.getOpcode() == ISD::SHL
                        ? dyn_cast<ConstantSDNode>(Field.getOperand(1))
                        : nullptr;
      if (!Shift || Shift->getZExtValue() != Pos)
        continue;
      Field = SkipMask(Field.getOperand(0), Mask >> Pos);
    }
    Ops[1] = Field;
    CurDAG->SelectNodeTo(N, TriCore::INSERT_RRPW, MVT::i32, Ops);
    return true;
  }
  return false;
}

SDValue TriCoreDAGToDAGISel::getPair(SDValue Even, SDValue Odd,
                                     const SDLoc &DL) {
  auto Index = [&](unsigned I) {
    return CurDAG->getTargetConstant(I, DL, MVT::i32);
  };
  SDValue Ops[] = {Index(TriCore::ERRegClassID), Even, Index(TriCore::sub_even),
                   Odd, Index(TriCore::sub_odd)};
  return SDValue(CurDAG->getMachineNode(TargetOpcode::REG_SEQUENCE, DL,
                                        MVT::Untyped, Ops),
                 0);
}

// Multiply, and add to or subtract from a 64-bit sum.
void TriCoreDAGToDAGISel::selectMAC64(SDNode *N, unsigned Opcode) {
  SDLoc DL(N);
  SDNode *Result = CurDAG->getMachineNode(
      Opcode, DL, MVT::Untyped, getPair(N->getOperand(0), N->getOperand(1), DL),
      N->getOperand(2), N->getOperand(3));
  for (auto [I, Sub] : {std::pair(0u, TriCore::sub_even),
                        std::pair(1u, TriCore::sub_odd)})
    if (N->hasAnyUseOfValue(I))
      ReplaceUses(SDValue(N, I), CurDAG->getTargetExtractSubreg(
                                     Sub, DL, MVT::i32, SDValue(Result, 0)));
  CurDAG->RemoveDeadNode(N);
}

// A load or store that also advances the pointer.
//
// Plans: 13@plans/20270101_223954_array-loops-post-increment.md
void TriCoreDAGToDAGISel::selectPostIncrement(SDNode *N) {
  SDLoc DL(N);
  auto *Access = cast<LSBaseSDNode>(N);
  assert(Access->getAddressingMode() == ISD::POST_INC &&
         "no other indexed mode is legal");
  auto *Load = dyn_cast<LoadSDNode>(N);
  bool IsSigned = Load && Load->getExtensionType() == ISD::SEXTLOAD;
  unsigned Opcode;
  switch (Access->getMemoryVT().getStoreSize()) {
  case 1:
    Opcode = !Load      ? TriCore::ST_B_BO_POST
             : IsSigned ? TriCore::LD_B_BO_POST
                        : TriCore::LD_BU_BO_POST;
    break;
  case 2:
    Opcode = !Load      ? TriCore::ST_H_BO_POST
             : IsSigned ? TriCore::LD_H_BO_POST
                        : TriCore::LD_HU_BO_POST;
    break;
  case 4:
    Opcode = Load ? TriCore::LD_W_BO_POST : TriCore::ST_W_BO_POST;
    break;
  default:
    llvm_unreachable("unexpected size of an indexed access");
  }
  SmallVector<SDValue, 4> Ops = {
      Access->getBasePtr(),
      getImm(cast<ConstantSDNode>(Access->getOffset())->getSExtValue(), DL)};
  if (!Load)
    Ops.push_back(cast<StoreSDNode>(N)->getValue());
  Ops.push_back(Access->getChain());
  // The results are in the same order: the value, the pointer, the chain.
  MachineSDNode *Result =
      CurDAG->getMachineNode(Opcode, DL, N->getVTList(), Ops);
  CurDAG->setNodeMemRefs(Result, {Access->getMemOperand()});
  ReplaceNode(N, Result);
}

// A floating-point constant is the integer with the same bits.
void TriCoreDAGToDAGISel::selectConstantFP(SDNode *N) {
  SDLoc DL(N);
  uint32_t Bits = cast<ConstantFPSDNode>(N)
                      ->getValueAPF()
                      .bitcastToAPInt()
                      .getZExtValue();
  if (isInt<16>(int32_t(Bits))) {
    CurDAG->SelectNodeTo(N, TriCore::MOV_RLC_Di, MVT::f32,
                         getImm(int32_t(Bits), DL));
    return;
  }
  int64_t Low = SignExtend64<16>(Bits);
  SDValue High = CurDAG->getTargetConstant((Bits - uint32_t(Low)) >> 16, DL,
                                           MVT::i32);
  if (!Low) {
    CurDAG->SelectNodeTo(N, TriCore::MOVH_RLC, MVT::f32, High);
    return;
  }
  SDValue Word(CurDAG->getMachineNode(TriCore::MOVH_RLC, DL, MVT::i32, High),
               0);
  CurDAG->SelectNodeTo(N, TriCore::ADDI_RLC, MVT::f32, Word, getImm(Low, DL));
}

// The operand of CMPSWAP.W and SWAPMSK.W is a pair, and the previous word
// replaces its even register. SWAP.W takes one register, and LDMST has no
// result.
void TriCoreDAGToDAGISel::selectAtomic(SDNode *N, unsigned Opcode,
                                       SDValue Value, SDValue Other) {
  SDLoc DL(N);
  bool IsIntrinsic = N->getOpcode() == ISD::INTRINSIC_W_CHAIN ||
                     N->getOpcode() == ISD::INTRINSIC_VOID;
  SDValue Base = N->getOperand(IsIntrinsic ? 2 : 1);
  int64_t Offset = 0;
  if (CurDAG->isBaseWithConstantOffset(Base)) {
    int64_t Imm = cast<ConstantSDNode>(Base.getOperand(1))->getSExtValue();
    if (isInt<10>(Imm)) {
      Offset = Imm;
      Base = Base.getOperand(0);
    }
  }
  SDValue Data = Other ? getPair(Value, Other, DL) : Value;
  SDValue Ops[] = {Base, getImm(Offset, DL), Data, N->getOperand(0)};
  bool HasResult = Opcode != TriCore::LDMST_BO;
  SDVTList Types =
      HasResult
          ? CurDAG->getVTList(Other ? MVT::Untyped : MVT::i32, MVT::Other)
          : CurDAG->getVTList(MVT::Other);
  MachineSDNode *Result = CurDAG->getMachineNode(Opcode, DL, Types, Ops);
  if (auto *Mem = dyn_cast<MemSDNode>(N))
    CurDAG->setNodeMemRefs(Result, {Mem->getMemOperand()});
  if (HasResult)
    ReplaceUses(SDValue(N, 0),
                Other ? CurDAG->getTargetExtractSubreg(TriCore::sub_even, DL,
                                                       MVT::i32,
                                                       SDValue(Result, 0))
                      : SDValue(Result, 0));
  ReplaceUses(SDValue(N, HasResult), SDValue(Result, HasResult));
  CurDAG->RemoveDeadNode(N);
}

void TriCoreDAGToDAGISel::Select(SDNode *N) {
  if (N->isMachineOpcode()) {
    N->setNodeId(-1);
    return;
  }
  SDLoc DL(N);
  auto Not = [&](SDValue V) {
    return SDValue(CurDAG->getMachineNode(TriCore::NOR_RC, DL, MVT::i32, V,
                                          getImm(0, DL)),
                   0);
  };
  switch (N->getOpcode()) {
  case ISD::ConstantFP:
    return selectConstantFP(N);
  case ISD::LOAD:
  case ISD::STORE:
    if (cast<LSBaseSDNode>(N)->isIndexed())
      return selectPostIncrement(N);
    break;
  case TriCoreISD::MADD64:
    return selectMAC64(N, TriCore::MADD_RRR2_EEDD);
  case TriCoreISD::MADDU64:
    return selectMAC64(N, TriCore::MADD_U_RRR2);
  case TriCoreISD::MSUB64:
    return selectMAC64(N, TriCore::MSUB_RRR2_EEDD);
  case TriCoreISD::MSUBU64:
    return selectMAC64(N, TriCore::MSUB_U_RRR2);
  // Operands: chain, address, expected value, new value.
  case ISD::ATOMIC_CMP_SWAP:
    return selectAtomic(N, TriCore::CMPSWAP_W_BO, N->getOperand(3),
                        N->getOperand(2));
  case ISD::ATOMIC_SWAP:
    return selectAtomic(N, TriCore::SWAP_W_BO, N->getOperand(2), SDValue());
  // Set the bits of the operand, or clear the bits that it does not have.
  case ISD::ATOMIC_LOAD_OR:
    return selectAtomic(N, TriCore::SWAPMSK_W_BO, N->getOperand(2),
                        N->getOperand(2));
  case ISD::ATOMIC_LOAD_AND:
    return selectAtomic(N, TriCore::SWAPMSK_W_BO, N->getOperand(2),
                        Not(N->getOperand(2)));
  case ISD::INTRINSIC_W_CHAIN:
    if (N->getConstantOperandVal(1) == Intrinsic::tricore_swapmsk_w)
      return selectAtomic(N, TriCore::SWAPMSK_W_BO, N->getOperand(3),
                          N->getOperand(4));
    break;
  case ISD::INTRINSIC_VOID:
    if (N->getConstantOperandVal(1) == Intrinsic::tricore_ldmst)
      return selectAtomic(N, TriCore::LDMST_BO, N->getOperand(3),
                          N->getOperand(4));
    break;
  case ISD::OR:
    if (selectInsert(N))
      return;
    break;
  case ISD::SRA:
  case ISD::SIGN_EXTEND_INREG:
    if (selectSignedBitField(N))
      return;
    break;
  case ISD::SMUL_LOHI:
    return selectPair(N, TriCore::MUL_RR2_EDD);
  case ISD::UMUL_LOHI:
    return selectPair(N, TriCore::MUL_U_RR2);
  case ISD::SDIVREM:
    return selectPair(N, TriCore::DIV_RR);
  case ISD::UDIVREM:
    return selectPair(N, TriCore::DIV_U_RR);
  case ISD::AND:
    if (selectBitField(N))
      return;
    break;
  }
  SelectCode(N);
}
