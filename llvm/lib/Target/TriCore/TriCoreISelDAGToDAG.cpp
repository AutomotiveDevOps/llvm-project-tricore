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
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-isel"
#define PASS_NAME "TriCore DAG->DAG Pattern Instruction Selection"

namespace {

class TriCoreDAGToDAGISel : public SelectionDAGISel {
public:
  TriCoreDAGToDAGISel(TriCoreTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  void Select(SDNode *N) override;
  bool SelectInlineAsmMemoryOperand(const SDValue &Op,
                                    InlineAsm::ConstraintCode Constraint,
                                    std::vector<SDValue> &OutOps) override;

private:
  bool selectFrameAddr(SDValue N, SDValue &Base, SDValue &Offset);
  bool selectAddr(SDValue N, SDValue &Base, SDValue &Offset);
  SDValue selectBase(SDValue N);
  void selectPair(SDNode *N, unsigned Opcode);
  bool selectBitField(SDNode *N);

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
  if (GetScale(Base))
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

void TriCoreDAGToDAGISel::Select(SDNode *N) {
  if (N->isMachineOpcode()) {
    N->setNodeId(-1);
    return;
  }
  switch (N->getOpcode()) {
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
