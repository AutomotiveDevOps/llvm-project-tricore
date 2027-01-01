//===-- TriCoreISelLowering.cpp - TriCore DAG lowering --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation";
// TriCore EABI v2.9, 2.2; TC-ABI-003 to TC-ABI-008, TC-CG-003 to TC-CG-007.
//
//===----------------------------------------------------------------------===//

#include "TriCoreISelLowering.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreMachineFunctionInfo.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

TriCoreTargetLowering::TriCoreTargetLowering(const TargetMachine &TM,
                                             const TriCoreSubtarget &STI)
    : TargetLowering(TM, STI) {
  // 32-bit integers and pointers are the only legal type. Their home is a data
  // register, and copies to address registers appear where an instruction
  // needs one. Floating-point values are in data registers too and use library
  // functions.
  addRegisterClass(MVT::i32, &TriCore::DRRegClass);
  computeRegisterProperties(STI.getRegisterInfo());

  setStackPointerRegisterToSaveRestore(TriCore::A10);
  setBooleanContents(ZeroOrOneBooleanContent);
  // The other schedulers need a type for register pairs.
  setSchedulingPreference(Sched::RegPressure);
  setMinFunctionAlignment(Align(2));
  // Atomic operations are library calls.
  setMaxAtomicSizeInBitsSupported(0);

  for (unsigned Op :
       {ISD::GlobalAddress, ISD::ExternalSymbol, ISD::BlockAddress,
        ISD::JumpTable, ISD::ConstantPool})
    setOperationAction(Op, MVT::i32, Custom);
  setOperationAction(ISD::GlobalTLSAddress, MVT::i32, Custom);

  setOperationAction(ISD::VASTART, MVT::Other, Custom);
  for (unsigned Op : {ISD::VAARG, ISD::VACOPY, ISD::VAEND, ISD::BR_JT,
                      ISD::BRCOND, ISD::STACKSAVE, ISD::STACKRESTORE})
    setOperationAction(Op, MVT::Other, Expand);
  setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i32, Expand);
  setOperationAction(ISD::FRAMEADDR, MVT::i32, Custom);
  setOperationAction(ISD::RETURNADDR, MVT::i32, Custom);

  // Carry chains use PSW.C.
  for (unsigned Op : {ISD::ADDC, ISD::ADDE, ISD::SUBC, ISD::SUBE})
    setOperationAction(Op, MVT::i32, Legal);

  // DIV and DIV.U give the quotient and the remainder, MUL and MUL.U can give
  // the full product.
  for (unsigned Op :
       {ISD::SDIVREM, ISD::UDIVREM, ISD::SMUL_LOHI, ISD::UMUL_LOHI})
    setOperationAction(Op, MVT::i32, Legal);
  for (unsigned Op : {ISD::SDIV, ISD::UDIV, ISD::SREM, ISD::UREM, ISD::MULHS,
                      ISD::MULHU})
    setOperationAction(Op, MVT::i32, Expand);

  for (unsigned Op : {ISD::ROTR, ISD::FSHR, ISD::CTTZ, ISD::SELECT_CC})
    setOperationAction(Op, MVT::i32, Expand);
  for (unsigned Op : {ISD::SHL_PARTS, ISD::SRL_PARTS, ISD::SRA_PARTS})
    setOperationAction(Op, MVT::i32, Custom);
  for (unsigned Op : {ISD::ROTL, ISD::FSHL, ISD::CTLZ, ISD::CTPOP, ISD::BSWAP,
                      ISD::BITREVERSE, ISD::ABS, ISD::SMIN, ISD::SMAX,
                      ISD::UMIN, ISD::UMAX})
    setOperationAction(Op, MVT::i32, Legal);
  for (MVT VT : {MVT::i1, MVT::i8, MVT::i16})
    setOperationAction(ISD::SIGN_EXTEND_INREG, VT, Legal);

  for (auto Ext : {ISD::EXTLOAD, ISD::ZEXTLOAD, ISD::SEXTLOAD})
    setLoadExtAction(Ext, MVT::i32, MVT::i1, Promote);

  // Every other trap becomes a call to abort().
  setOperationAction(ISD::TRAP, MVT::Other, Expand);
  setOperationAction(ISD::DEBUGTRAP, MVT::Other, Legal);
}

//===----------------------------------------------------------------------===//
// Calling convention
//===----------------------------------------------------------------------===//

static void checkCallingConv(CallingConv::ID CC) {
  switch (CC) {
  case CallingConv::C:
  case CallingConv::Fast:
  case CallingConv::Cold:
    return;
  }
  reportFatalUsageError("unsupported calling convention");
}

// Reference: TriCore EABI v2.9, 2.2.3 and 2.2.4. Data registers and address
// registers are assigned independently of each other, and a 64-bit value takes
// the first free even pair.
static bool CC_TriCore(unsigned ValNo, MVT ValVT, MVT LocVT,
                       CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy Flags,
                       Type *OrigTy, CCState &State) {
  static const MCPhysReg DataRegs[] = {TriCore::D4, TriCore::D5, TriCore::D6,
                                       TriCore::D7};
  static const MCPhysReg PairRegs[] = {TriCore::E4, TriCore::E6};
  static const MCPhysReg AddressRegs[] = {TriCore::A4, TriCore::A5, TriCore::A6,
                                          TriCore::A7};
  assert(LocVT == MVT::i32 && "every argument is made of 32-bit parts");

  auto AssignStack = [&](CCValAssign &Loc) {
    Loc.convertToMem(State.AllocateStack(4, Align(4)));
    State.addLoc(Loc);
  };

  // Collect the parts of a larger value, because they stay together.
  SmallVectorImpl<CCValAssign> &Parts = State.getPendingLocs();
  if (Flags.isSplit() || !Parts.empty()) {
    Parts.push_back(CCValAssign::getPending(ValNo, ValVT, LocVT, LocInfo));
    if (!Flags.isSplitEnd())
      return false;
    MCRegister Pair;
    if (Parts.size() == 2 && !Flags.isVarArg())
      Pair = State.AllocateReg(PairRegs);
    if (Pair) {
      const TargetRegisterInfo &TRI =
          *State.getMachineFunction().getSubtarget().getRegisterInfo();
      Parts[0].convertToReg(TRI.getSubReg(Pair, TriCore::sub_even));
      Parts[1].convertToReg(TRI.getSubReg(Pair, TriCore::sub_odd));
      State.addLoc(Parts[0]);
      State.addLoc(Parts[1]);
    } else {
      for (CCValAssign &Loc : Parts)
        AssignStack(Loc);
    }
    Parts.clear();
    return false;
  }

  // The address of a returned structure has no pointer flag when the code
  // generator adds it.
  bool IsPointer = Flags.isPointer() || Flags.isByVal() || Flags.isSRet();
  MCRegister Reg;
  if (!Flags.isVarArg())
    Reg = State.AllocateReg(IsPointer ? ArrayRef(AddressRegs)
                                      : ArrayRef(DataRegs));
  if (Reg) {
    State.addLoc(CCValAssign::getReg(ValNo, ValVT, Reg, LocVT, LocInfo));
    return false;
  }
  CCValAssign Loc = CCValAssign::getPending(ValNo, ValVT, LocVT, LocInfo);
  AssignStack(Loc);
  return false;
}

// Reference: TriCore EABI v2.9, 2.2.5. A value that does not fit is returned in
// memory.
static bool RetCC_TriCore(unsigned ValNo, MVT ValVT, MVT LocVT,
                          CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy Flags,
                          Type *OrigTy, CCState &State) {
  static const MCPhysReg DataRegs[] = {TriCore::D2, TriCore::D3};
  static const MCPhysReg AddressRegs[] = {TriCore::A2, TriCore::A3};
  MCRegister Reg = State.AllocateReg(Flags.isPointer() ? AddressRegs
                                                       : DataRegs);
  if (!Reg)
    return true;
  State.addLoc(CCValAssign::getReg(ValNo, ValVT, Reg, LocVT, LocInfo));
  return false;
}

SDValue TriCoreTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CC, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  checkCallingConv(CC);
  MachineFunction &MF = DAG.getMachineFunction();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  // The EABI does not say which registers a landing pad receives.
  if (MF.getFunction().hasPersonalityFn())
    DAG.getContext()->diagnose(DiagnosticInfoUnsupported(
        MF.getFunction(), "exception handling is not supported",
        DL.getDebugLoc()));

  SmallVector<CCValAssign, 16> Locs;
  CCState State(CC, IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeFormalArguments(Ins, CC_TriCore);

  // A structure that is passed by value arrives as an address, which is the
  // value that the function expects.
  for (const CCValAssign &VA : Locs) {
    if (VA.isRegLoc()) {
      bool IsAddress = TriCore::ARRegClass.contains(VA.getLocReg());
      const TargetRegisterClass *RC =
          IsAddress ? &TriCore::ARRegClass : &TriCore::DRRegClass;
      Register Reg = MF.addLiveIn(VA.getLocReg(), RC);
      InVals.push_back(DAG.getCopyFromReg(Chain, DL, Reg, MVT::i32));
    } else {
      int FI = MFI.CreateFixedObject(4, VA.getLocMemOffset(),
                                     /*IsImmutable=*/true);
      SDValue Address = DAG.getFrameIndex(FI, MVT::i32);
      MachinePointerInfo Info = MachinePointerInfo::getFixedStack(MF, FI);
      // The caller does not have to extend a small argument on the stack
      // (EABI v2.9, 2.2.3.1), but the function expects it extended.
      const ISD::InputArg &In = Ins[VA.getValNo()];
      if (In.ArgVT.isScalarInteger() && In.ArgVT.getSizeInBits() < 32 &&
          (In.Flags.isSExt() || In.Flags.isZExt()))
        InVals.push_back(DAG.getExtLoad(
            In.Flags.isSExt() ? ISD::SEXTLOAD : ISD::ZEXTLOAD, DL, MVT::i32,
            Chain, Address, Info,
            In.ArgVT.getSizeInBits() <= 8 ? MVT::i8 : MVT::i16));
      else
        InVals.push_back(DAG.getLoad(MVT::i32, DL, Chain, Address, Info));
    }
  }

  // All variable arguments are on the stack, after the last fixed one.
  if (IsVarArg)
    MF.getInfo<TriCoreMachineFunctionInfo>()->setVarArgsFrameIndex(
        MFI.CreateFixedObject(4, State.getStackSize(), /*IsImmutable=*/true));
  return Chain;
}

SDValue
TriCoreTargetLowering::LowerCall(CallLoweringInfo &CLI,
                                 SmallVectorImpl<SDValue> &InVals) const {
  SelectionDAG &DAG = CLI.DAG;
  const SDLoc &DL = CLI.DL;
  SDValue Chain = CLI.Chain;
  MachineFunction &MF = DAG.getMachineFunction();
  checkCallingConv(CLI.CallConv);

  // Each call takes a context save area, so a tail call is a normal call.
  if (CLI.CB && CLI.CB->isMustTailCall())
    reportFatalUsageError("musttail calls are not supported on TriCore");
  CLI.IsTailCall = false;

  SmallVector<CCValAssign, 16> Locs;
  CCState State(CLI.CallConv, CLI.IsVarArg, MF, Locs, *DAG.getContext());
  State.AnalyzeCallOperands(CLI.Outs, CC_TriCore);
  unsigned Size = alignTo(State.getStackSize(), Align(8));

  // Structures that are passed by value: pass the address of a copy. The copy
  // may itself be a call, so it comes before this call starts.
  SmallVector<SDValue, 32> Values(CLI.OutVals);
  for (auto [Out, Value] : zip_equal(CLI.Outs, Values)) {
    if (!Out.Flags.isByVal())
      continue;
    uint64_t Bytes = Out.Flags.getByValSize();
    Align Alignment = Out.Flags.getNonZeroByValAlign();
    int FI = MF.getFrameInfo().CreateStackObject(std::max<uint64_t>(Bytes, 1),
                                                 Alignment, /*isSpillSlot=*/
                                                 false);
    SDValue Copy = DAG.getFrameIndex(FI, MVT::i32);
    if (Bytes)
      Chain = DAG.getMemcpy(Chain, DL, Copy, Value,
                            DAG.getConstant(Bytes, DL, MVT::i32), Alignment,
                            Alignment, /*isVol=*/false, /*AlwaysInline=*/false,
                            /*CI=*/nullptr, std::nullopt, MachinePointerInfo(),
                            MachinePointerInfo());
    Value = Copy;
  }

  Chain = DAG.getCALLSEQ_START(Chain, Size, 0, DL);

  SmallVector<std::pair<Register, SDValue>, 8> RegArgs;
  SmallVector<SDValue, 8> Stores;
  for (const CCValAssign &VA : Locs) {
    SDValue Value = Values[VA.getValNo()];
    if (VA.isRegLoc()) {
      RegArgs.emplace_back(VA.getLocReg(), Value);
      continue;
    }
    SDValue Address = DAG.getNode(
        ISD::ADD, DL, MVT::i32, DAG.getRegister(TriCore::A10, MVT::i32),
        DAG.getConstant(VA.getLocMemOffset(), DL, MVT::i32));
    Stores.push_back(DAG.getStore(
        Chain, DL, Value, Address,
        MachinePointerInfo::getStack(MF, VA.getLocMemOffset())));
  }
  if (!Stores.empty())
    Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, Stores);

  SDValue Glue;
  for (auto &[Reg, Value] : RegArgs) {
    Chain = DAG.getCopyToReg(Chain, DL, Reg, Value, Glue);
    Glue = Chain.getValue(1);
  }

  // CALL reaches 16 MiB, and the linker redirects calls beyond that
  // (EABI v2.9, 2.5.2). The large code model calls through a register.
  SDValue Callee = CLI.Callee;
  if (getTargetMachine().getCodeModel() != CodeModel::Large) {
    if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
      Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL, MVT::i32,
                                          G->getOffset());
    else if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
      Callee = DAG.getTargetExternalSymbol(E->getSymbol(), MVT::i32);
  }

  SmallVector<SDValue, 12> Ops = {Chain, Callee};
  for (auto &[Reg, Value] : RegArgs)
    Ops.push_back(DAG.getRegister(Reg, MVT::i32));
  const TargetRegisterInfo &TRI = *MF.getSubtarget().getRegisterInfo();
  Ops.push_back(
      DAG.getRegisterMask(TRI.getCallPreservedMask(MF, CLI.CallConv)));
  if (Glue)
    Ops.push_back(Glue);
  Chain = DAG.getNode(TriCoreISD::CALL, DL,
                      DAG.getVTList(MVT::Other, MVT::Glue), Ops);
  Chain = DAG.getCALLSEQ_END(Chain, Size, 0, Chain.getValue(1), DL);
  Glue = Chain.getValue(1);

  SmallVector<CCValAssign, 4> RetLocs;
  CCState RetState(CLI.CallConv, CLI.IsVarArg, MF, RetLocs, *DAG.getContext());
  RetState.AnalyzeCallResult(CLI.Ins, RetCC_TriCore);
  for (const CCValAssign &VA : RetLocs) {
    SDValue Value =
        DAG.getCopyFromReg(Chain, DL, VA.getLocReg(), MVT::i32, Glue);
    Chain = Value.getValue(1);
    Glue = Value.getValue(2);
    InVals.push_back(Value);
  }
  return Chain;
}

bool TriCoreTargetLowering::CanLowerReturn(
    CallingConv::ID CC, MachineFunction &MF, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs, LLVMContext &Context,
    const Type *RetTy) const {
  SmallVector<CCValAssign, 4> Locs;
  CCState State(CC, IsVarArg, MF, Locs, Context);
  return State.CheckReturn(Outs, RetCC_TriCore);
}

SDValue
TriCoreTargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CC,
                                   bool IsVarArg,
                                   const SmallVectorImpl<ISD::OutputArg> &Outs,
                                   const SmallVectorImpl<SDValue> &OutVals,
                                   const SDLoc &DL, SelectionDAG &DAG) const {
  SmallVector<CCValAssign, 4> Locs;
  CCState State(CC, IsVarArg, DAG.getMachineFunction(), Locs,
                *DAG.getContext());
  State.AnalyzeReturn(Outs, RetCC_TriCore);

  SDValue Glue;
  SmallVector<SDValue, 4> Ops = {Chain};
  for (const CCValAssign &VA : Locs) {
    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(),
                             OutVals[VA.getValNo()], Glue);
    Glue = Chain.getValue(1);
    Ops.push_back(DAG.getRegister(VA.getLocReg(), MVT::i32));
  }
  Ops[0] = Chain;
  if (Glue)
    Ops.push_back(Glue);
  return DAG.getNode(TriCoreISD::RET_GLUE, DL, MVT::Other, Ops);
}

//===----------------------------------------------------------------------===//
// Operations
//===----------------------------------------------------------------------===//

// An address is "hi:symbol" shifted left by 16 bits plus the signed
// "lo:symbol".
static SDValue getAddress(SDValue Op, SelectionDAG &DAG) {
  SDLoc DL(Op);
  auto Part = [&](unsigned Node, unsigned Flags) {
    SDValue Symbol;
    if (auto *G = dyn_cast<GlobalAddressSDNode>(Op))
      Symbol = DAG.getTargetGlobalAddress(G->getGlobal(), DL, MVT::i32,
                                          G->getOffset(), Flags);
    else if (auto *E = dyn_cast<ExternalSymbolSDNode>(Op))
      Symbol = DAG.getTargetExternalSymbol(E->getSymbol(), MVT::i32, Flags);
    else if (auto *B = dyn_cast<BlockAddressSDNode>(Op))
      Symbol = DAG.getTargetBlockAddress(B->getBlockAddress(), MVT::i32,
                                         B->getOffset(), Flags);
    else if (auto *J = dyn_cast<JumpTableSDNode>(Op))
      Symbol = DAG.getTargetJumpTable(J->getIndex(), MVT::i32, Flags);
    else {
      auto *C = cast<ConstantPoolSDNode>(Op);
      Symbol = DAG.getTargetConstantPool(C->getConstVal(), MVT::i32,
                                         C->getAlign(), C->getOffset(), Flags);
    }
    return DAG.getNode(Node, DL, MVT::i32, Symbol);
  };
  return DAG.getNode(ISD::ADD, DL, MVT::i32,
                     Part(TriCoreISD::HI, TriCoreII::MO_HI),
                     Part(TriCoreISD::LO, TriCoreII::MO_LO));
}

static void reportUnsupported(SDValue Op, SelectionDAG &DAG, const char *Text) {
  DAG.getContext()->diagnose(
      DiagnosticInfoUnsupported(DAG.getMachineFunction().getFunction(), Text,
                                SDLoc(Op).getDebugLoc()));
}

SDValue TriCoreTargetLowering::LowerOperation(SDValue Op,
                                              SelectionDAG &DAG) const {
  switch (Op.getOpcode()) {
  case ISD::GlobalAddress:
  case ISD::ExternalSymbol:
  case ISD::BlockAddress:
  case ISD::JumpTable:
  case ISD::ConstantPool:
    return getAddress(Op, DAG);
  case ISD::GlobalTLSAddress:
    reportUnsupported(Op, DAG, "thread-local variables are not supported");
    return DAG.getPOISON(MVT::i32);
  case ISD::SHL_PARTS:
  case ISD::SRL_PARTS:
  case ISD::SRA_PARTS: {
    SDValue Lo, Hi;
    expandShiftParts(Op.getNode(), Lo, Hi, DAG);
    return DAG.getMergeValues({Lo, Hi}, SDLoc(Op));
  }
  case ISD::VASTART:
    return lowerVAStart(Op, DAG);
  case ISD::FRAMEADDR:
    return lowerFrameAddress(Op, DAG);
  case ISD::RETURNADDR:
    return lowerReturnAddress(Op, DAG);
  }
  llvm_unreachable("unexpected operation");
}

SDValue TriCoreTargetLowering::lowerVAStart(SDValue Op,
                                            SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  int FI = MF.getInfo<TriCoreMachineFunctionInfo>()->getVarArgsFrameIndex();
  const Value *SV = cast<SrcValueSDNode>(Op.getOperand(2))->getValue();
  return DAG.getStore(Op.getOperand(0), SDLoc(Op),
                      DAG.getFrameIndex(FI, MVT::i32), Op.getOperand(1),
                      MachinePointerInfo(SV));
}

// The registers of the callers are in context save areas, so only the current
// function is accessible.
SDValue TriCoreTargetLowering::lowerFrameAddress(SDValue Op,
                                                 SelectionDAG &DAG) const {
  if (Op.getConstantOperandVal(0)) {
    reportUnsupported(Op, DAG, "only the current frame address is available");
    return DAG.getConstant(0, SDLoc(Op), MVT::i32);
  }
  DAG.getMachineFunction().getFrameInfo().setFrameAddressIsTaken(true);
  return DAG.getCopyFromReg(DAG.getEntryNode(), SDLoc(Op), TriCore::A14,
                            MVT::i32);
}

SDValue TriCoreTargetLowering::lowerReturnAddress(SDValue Op,
                                                  SelectionDAG &DAG) const {
  if (Op.getConstantOperandVal(0)) {
    reportUnsupported(Op, DAG, "only the current return address is available");
    return DAG.getConstant(0, SDLoc(Op), MVT::i32);
  }
  MachineFunction &MF = DAG.getMachineFunction();
  MF.getFrameInfo().setReturnAddressIsTaken(true);
  Register Reg = MF.addLiveIn(TriCore::A11, &TriCore::ARRegClass);
  return DAG.getCopyFromReg(DAG.getEntryNode(), SDLoc(Op), Reg, MVT::i32);
}

//===----------------------------------------------------------------------===//
// Hints for generic code
//===----------------------------------------------------------------------===//

bool TriCoreTargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                                  const AddrMode &AM, Type *Ty,
                                                  unsigned AS,
                                                  Instruction *I) const {
  // A base register with a 16-bit offset, or a symbol with its offset.
  if (AM.Scale || AM.ScalableOffset)
    return false;
  if (AM.BaseGV)
    return !AM.HasBaseReg;
  return isInt<16>(AM.BaseOffs);
}

bool TriCoreTargetLowering::isLegalICmpImmediate(int64_t Imm) const {
  return isInt<9>(Imm);
}

bool TriCoreTargetLowering::isLegalAddImmediate(int64_t Imm) const {
  return isInt<16>(Imm);
}

//===----------------------------------------------------------------------===//
// Inline assembly
//===----------------------------------------------------------------------===//

TargetLowering::ConstraintType
TriCoreTargetLowering::getConstraintType(StringRef Constraint) const {
  if (Constraint == "d" || Constraint == "a")
    return C_RegisterClass;
  if (Constraint.size() == 3 && Constraint[0] == 'K')
    return C_Immediate;
  return TargetLowering::getConstraintType(Constraint);
}

// Ks<w> and Ku<w> are signed and unsigned immediates. The width is one digit in
// base 36, so that Ksg has 16 bits.
void TriCoreTargetLowering::LowerAsmOperandForConstraint(
    SDValue Op, StringRef Constraint, std::vector<SDValue> &Ops,
    SelectionDAG &DAG) const {
  unsigned Width;
  if (Constraint.size() != 3 || Constraint[0] != 'K' ||
      Constraint.drop_front(2).getAsInteger(36, Width) || Width < 1 ||
      Width > 16)
    return TargetLowering::LowerAsmOperandForConstraint(Op, Constraint, Ops,
                                                        DAG);
  const auto *C = dyn_cast<ConstantSDNode>(Op);
  if (!C)
    return;
  int64_t Value = C->getSExtValue();
  if (Constraint[1] == 's' ? isIntN(Width, Value)
                           : isUIntN(Width, C->getZExtValue()))
    Ops.push_back(
        DAG.getSignedTargetConstant(Value, SDLoc(Op), Op.getValueType()));
}

std::pair<unsigned, const TargetRegisterClass *>
TriCoreTargetLowering::getRegForInlineAsmConstraint(
    const TargetRegisterInfo *TRI, StringRef Constraint, MVT VT) const {
  if (Constraint == "d" || Constraint == "r")
    return {0, &TriCore::DRRegClass};
  if (Constraint == "a")
    return {0, &TriCore::ARRegClass};
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}
