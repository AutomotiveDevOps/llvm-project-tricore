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
#include "MCTargetDesc/TriCoreInstPrinter.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TriCore.h"
#include "TriCoreMachineFunctionInfo.h"
#include "TriCoreSubtarget.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicsTriCore.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/KnownBits.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

TriCoreTargetLowering::TriCoreTargetLowering(const TargetMachine &TM,
                                             const TriCoreSubtarget &STI)
    : TargetLowering(TM, STI) {
  // The home of 32-bit integers and pointers is a data register, and copies to
  // address registers appear where an instruction needs one. Floating-point
  // values are in data registers too. Double precision, and single precision
  // without the FPU, use library functions.
  addRegisterClass(MVT::i32, &TriCore::DRRegClass);
  if (STI.hasFPU())
    addRegisterClass(MVT::f32, &TriCore::DRRegClass);
  computeRegisterProperties(STI.getRegisterInfo());

  setStackPointerRegisterToSaveRestore(TriCore::A10);
  setBooleanContents(ZeroOrOneBooleanContent);
  // The other schedulers need a type for register pairs.
  setSchedulingPreference(Sched::RegPressure);
  setMinFunctionAlignment(Align(2));
  // CMPSWAP.W, SWAP.W and SWAPMSK.W work on words. Larger atomic operations are
  // library calls.
  setMaxAtomicSizeInBitsSupported(32);
  setMinCmpXchgSizeInBits(32);
  setOperationAction(ISD::ATOMIC_FENCE, MVT::Other, Custom);
  // By default, a small atomic load would become a CMPSWAP.W of a full word.
  setAtomicLoadExtAction({ISD::EXTLOAD, ISD::SEXTLOAD, ISD::ZEXTLOAD},
                         MVT::i32, {MVT::i8, MVT::i16}, Legal);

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
                      ISD::UMIN, ISD::UMAX, ISD::SADDSAT, ISD::UADDSAT,
                      ISD::SSUBSAT, ISD::USUBSAT, ISD::SSHLSAT, ISD::ABDS})
    setOperationAction(Op, MVT::i32, Legal);
  for (MVT VT : {MVT::i1, MVT::i8, MVT::i16})
    setOperationAction(ISD::SIGN_EXTEND_INREG, VT, Legal);

  for (auto Ext : {ISD::EXTLOAD, ISD::ZEXTLOAD, ISD::SEXTLOAD})
    setLoadExtAction(Ext, MVT::i32, MVT::i1, Promote);

  // The load or store also advances the pointer.
  for (MVT VT : {MVT::i8, MVT::i16, MVT::i32, MVT::f32}) {
    setIndexedLoadAction(ISD::POST_INC, VT, Legal);
    setIndexedStoreAction(ISD::POST_INC, VT, Legal);
  }

  // The DSP intrinsics, also with 64-bit operands.
  setOperationAction(ISD::INTRINSIC_WO_CHAIN, {MVT::Other, MVT::i64}, Custom);

  // MADD and MSUB with a 64-bit sum.
  setTargetDAGCombine({ISD::ADD, ISD::SUB});

  if (STI.hasFPU()) {
    IsStrictFPEnabled = true;
    for (unsigned Op :
         {ISD::STRICT_FADD, ISD::STRICT_FSUB, ISD::STRICT_FMUL,
          ISD::STRICT_FDIV, ISD::FMA, ISD::STRICT_FMA, ISD::FCOPYSIGN,
          ISD::ConstantFP, ISD::FP16_TO_FP, ISD::STRICT_FP16_TO_FP})
      setOperationAction(Op, MVT::f32, Legal);
    for (unsigned Op :
         {ISD::FP_TO_SINT, ISD::FP_TO_UINT, ISD::SINT_TO_FP, ISD::UINT_TO_FP,
          ISD::STRICT_FP_TO_SINT, ISD::STRICT_FP_TO_UINT,
          ISD::STRICT_SINT_TO_FP, ISD::STRICT_UINT_TO_FP})
      setOperationAction(Op, MVT::i32, Legal);
    // FTOI uses the rounding mode, as lrintf does.
    setOperationAction({ISD::LRINT, ISD::STRICT_LRINT}, MVT::f32, Legal);
    setOperationAction(ISD::FP_TO_FP16, MVT::f32, Legal);
    setOperationAction(ISD::STRICT_FP_TO_FP16, MVT::f32, Legal);
    setOperationAction({ISD::FP_TO_SINT_SAT, ISD::FP_TO_UINT_SAT}, MVT::i32,
                       Custom);
    for (unsigned Op : {ISD::SETCC, ISD::STRICT_FSETCC, ISD::STRICT_FSETCCS,
                        ISD::BR_CC})
      setOperationAction(Op, MVT::f32, Custom);
    for (unsigned Op : {ISD::SELECT_CC, ISD::FSQRT, ISD::FREM, ISD::FPOW,
                        ISD::FSIN, ISD::FCOS, ISD::FSINCOS})
      setOperationAction(Op, MVT::f32, Expand);
  }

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

// Nobody passes arguments to a handler or takes its result. The only argument
// is the trap identification number.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
// handlers"; TC-ABI-012.
static void checkHandler(const MachineFunction &MF) {
  using Kind = TriCoreMachineFunctionInfo::HandlerKind;
  const Function &F = MF.getFunction();
  Kind Handler = MF.getInfo<TriCoreMachineFunctionInfo>()->getHandlerKind();
  if (Handler == Kind::None)
    return;
  auto Error = [&](const char *Message) {
    F.getContext().diagnose(DiagnosticInfoUnsupported(F, Message));
  };
  if (Handler == Kind::Invalid)
    return Error("unknown value of the attribute \"interrupt\"");
  unsigned MaxArgs = Handler == Kind::Interrupt ? 0 : 1;
  if (!F.getReturnType()->isVoidTy() || F.isVarArg() ||
      F.arg_size() > MaxArgs || any_of(F.args(), [](const Argument &Arg) {
        return !Arg.getType()->isIntegerTy() ||
               Arg.getType()->getIntegerBitWidth() > 32;
      }))
    Error("a handler must return void and can only have the trap "
          "identification number as an argument");
  if (F.hasFnAttribute("interrupt-priority") &&
      (Handler != Kind::Interrupt ||
       F.getFnAttributeAsParsedInteger("interrupt-priority", 256) > 255))
    Error("invalid interrupt priority");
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
  checkHandler(MF);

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

// The DAG combiner moves the offset of an array element into the symbol, which
// gives every element an address of its own. If all uses add an index, the
// accesses can contain the offset and share the address.
//
// Plans: 19@plans/20270101_223954_array-loops-post-increment.md
static SDValue lowerGlobalAddress(SDValue Op, SelectionDAG &DAG) {
  auto *G = cast<GlobalAddressSDNode>(Op);
  if (!G->getOffset() || !isInt<16>(G->getOffset()) ||
      !all_of(Op->users(), [&](SDNode *User) {
        return User->getOpcode() == ISD::ADD &&
               !isa<ConstantSDNode>(User->getOperand(1)) &&
               all_of(User->users(), [&](SDNode *Access) {
                 auto *Mem = dyn_cast<LSBaseSDNode>(Access);
                 return Mem && Mem->getBasePtr().getNode() == User;
               });
      }))
    return getAddress(Op, DAG);
  SDLoc DL(Op);
  SDValue Symbol = DAG.getGlobalAddress(G->getGlobal(), DL, MVT::i32);
  return DAG.getNode(ISD::ADD, DL, MVT::i32, getAddress(Symbol, DAG),
                     DAG.getSignedConstant(G->getOffset(), DL, MVT::i32));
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
    return lowerGlobalAddress(Op, DAG);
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
  case ISD::ATOMIC_FENCE:
    // A fence for the same thread, such as atomic_signal_fence, only stops the
    // compiler.
    if (Op.getConstantOperandVal(2) == SyncScope::SingleThread)
      return DAG.getNode(ISD::MEMBARRIER, SDLoc(Op), MVT::Other,
                         Op.getOperand(0));
    return Op;
  case ISD::SETCC:
  case ISD::STRICT_FSETCC:
  case ISD::STRICT_FSETCCS:
  case ISD::BR_CC:
    return lowerFPCompare(Op, DAG);
  case ISD::INTRINSIC_WO_CHAIN:
    return lowerDSPIntrinsic(Op, DAG);
  case ISD::FP_TO_SINT_SAT:
  case ISD::FP_TO_UINT_SAT:
    return lowerFPToIntSat(Op, DAG);
  case ISD::VASTART:
    return lowerVAStart(Op, DAG);
  case ISD::FRAMEADDR:
    return lowerFrameAddress(Op, DAG);
  case ISD::RETURNADDR:
    return lowerReturnAddress(Op, DAG);
  }
  llvm_unreachable("unexpected operation");
}

void TriCoreTargetLowering::ReplaceNodeResults(
    SDNode *N, SmallVectorImpl<SDValue> &Results, SelectionDAG &DAG) const {
  if (N->getOpcode() == ISD::INTRINSIC_WO_CHAIN)
    if (SDValue Result = lowerDSPIntrinsic(SDValue(N, 0), DAG))
      Results.push_back(Result);
}

// Put two words into a register of the class ER.
static SDValue getDataPair(SelectionDAG &DAG, const SDLoc &DL, SDValue Lo,
                           SDValue Hi) {
  auto Index = [&](unsigned I) {
    return DAG.getTargetConstant(I, DL, MVT::i32);
  };
  SDValue Ops[] = {Index(TriCore::ERRegClassID), Lo, Index(TriCore::sub_even),
                   Hi, Index(TriCore::sub_odd)};
  return SDValue(
      DAG.getMachineNode(TargetOpcode::REG_SEQUENCE, DL, MVT::Untyped, Ops), 0);
}

// Get the 64-bit integer from a register of the class ER.
static SDValue splitDataPair(SelectionDAG &DAG, const SDLoc &DL, SDValue Pair) {
  return DAG.getNode(
      ISD::BUILD_PAIR, DL, MVT::i64,
      DAG.getTargetExtractSubreg(TriCore::sub_even, DL, MVT::i32, Pair),
      DAG.getTargetExtractSubreg(TriCore::sub_odd, DL, MVT::i32, Pair));
}

// Select the instruction of a DSP intrinsic here, because 64-bit operands are
// in a pair of registers, and i64 is not a legal type later on.
SDValue TriCoreTargetLowering::lowerDSPIntrinsic(SDValue Op,
                                                 SelectionDAG &DAG) const {
  struct Entry {
    unsigned Intrinsic, Opcode, ConstantOpcode;
    int Min, Max; // Limits of the constant.
  };
  static const Entry Table[] = {
#define TRICORE_DSP(INTRINSIC, OPCODE, CONSTANT_OPCODE, MIN, MAX)              \
  {Intrinsic::INTRINSIC, TriCore::OPCODE, TriCore::CONSTANT_OPCODE, MIN, MAX},
#include "TriCoreDSPIntrinsics.def"
#undef TRICORE_DSP
  };
  const Entry *E = find_if(Table, [&](const Entry &E) {
    return E.Intrinsic == Op.getConstantOperandVal(0);
  });
  if (E == std::end(Table))
    return Op;

  SDLoc DL(Op);
  SmallVector<SDValue, 4> Ops;
  for (SDValue V : drop_begin(Op->op_values())) {
    if (V.getValueType() == MVT::i64) {
      auto [Lo, Hi] = DAG.SplitScalar(V, DL, MVT::i32, MVT::i32);
      V = getDataPair(DAG, DL, Lo, Hi);
    }
    Ops.push_back(V);
  }

  unsigned Opcode = E->Opcode;
  auto *C = dyn_cast<ConstantSDNode>(Ops.back());
  if (C && C->getSExtValue() >= E->Min && C->getSExtValue() <= E->Max) {
    Opcode = E->ConstantOpcode;
    Ops.back() = DAG.getSignedTargetConstant(C->getSExtValue(), DL, MVT::i32);
  }

  EVT VT = Op.getValueType();
  bool IsPair = VT == MVT::i64;
  SDValue Result(
      DAG.getMachineNode(Opcode, DL, IsPair ? EVT(MVT::Untyped) : VT, Ops), 0);
  return IsPair ? splitDataPair(DAG, DL, Result) : Result;
}

// Bit 0 of the result of CMP.F is "less", bit 1 is "equal", bit 2 is "greater"
// and bit 3 is "unordered". It does not raise an exception for a quiet NaN, also
// not for an ordered comparison.
SDValue TriCoreTargetLowering::lowerFPCompare(SDValue Op,
                                              SelectionDAG &DAG) const {
  SDLoc DL(Op);
  bool IsBranch = Op.getOpcode() == ISD::BR_CC;
  bool IsStrict = Op->isStrictFPOpcode();
  unsigned First = IsBranch ? 2 : IsStrict ? 1 : 0;
  ISD::CondCode CC =
      cast<CondCodeSDNode>(Op.getOperand(IsBranch ? 1 : First + 2))->get();
  SDValue LHS = Op.getOperand(First), RHS = Op.getOperand(First + 1);

  // The codes above SETTRUE do not care about NaNs.
  unsigned Mask = 0;
  Mask |= CC & ISD::SETOLT ? 1 : 0;
  Mask |= CC & ISD::SETOEQ ? 2 : 0;
  Mask |= CC & ISD::SETOGT ? 4 : 0;
  Mask |= CC <= ISD::SETTRUE && (CC & ISD::SETUO) ? 8 : 0;

  SDValue Flags, Chain;
  if (IsStrict) {
    Flags = DAG.getNode(TriCoreISD::STRICT_CMPF, DL,
                        DAG.getVTList(MVT::i32, MVT::Other),
                        {Op.getOperand(0), LHS, RHS}, Op->getFlags());
    Chain = Flags.getValue(1);
  } else {
    Flags = DAG.getNode(TriCoreISD::CMPF, DL, MVT::i32, LHS, RHS);
  }
  SDValue Bits = DAG.getNode(ISD::AND, DL, MVT::i32, Flags,
                             DAG.getConstant(Mask, DL, MVT::i32));
  SDValue Zero = DAG.getConstant(0, DL, MVT::i32);
  if (IsBranch)
    return DAG.getNode(ISD::BR_CC, DL, MVT::Other, Op.getOperand(0),
                       DAG.getCondCode(ISD::SETNE), Bits, Zero,
                       Op.getOperand(4));
  SDValue Result = DAG.getSetCC(DL, MVT::i32, Bits, Zero, ISD::SETNE);
  return IsStrict ? DAG.getMergeValues({Result, Chain}, DL) : Result;
}

// FTOIZ and FTOUZ saturate to 32 bits and give 0 for a NaN.
SDValue TriCoreTargetLowering::lowerFPToIntSat(SDValue Op,
                                               SelectionDAG &DAG) const {
  if (Op.getOperand(0).getValueType() != MVT::f32)
    return SDValue();
  unsigned Width =
      cast<VTSDNode>(Op.getOperand(1))->getVT().getScalarSizeInBits();
  if (Width == 32)
    return Op;
  SDLoc DL(Op);
  SDValue Word = DAG.getNode(Op.getOpcode(), DL, MVT::i32, Op.getOperand(0),
                             DAG.getValueType(MVT::i32));
  if (Op.getOpcode() == ISD::FP_TO_UINT_SAT)
    return DAG.getNode(
        ISD::UMIN, DL, MVT::i32, Word,
        DAG.getConstant(APInt::getLowBitsSet(32, Width), DL, MVT::i32));
  Word = DAG.getNode(
      ISD::SMAX, DL, MVT::i32, Word,
      DAG.getConstant(APInt::getSignedMinValue(Width).sext(32), DL, MVT::i32));
  return DAG.getNode(
      ISD::SMIN, DL, MVT::i32, Word,
      DAG.getConstant(APInt::getSignedMaxValue(Width).sext(32), DL, MVT::i32));
}

void TriCoreTargetLowering::computeKnownBitsForTargetNode(
    const SDValue Op, KnownBits &Known, const APInt &DemandedElts,
    const SelectionDAG &DAG, unsigned Depth) const {
  Known.resetAll();
  if (Op.getResNo() == 0 && (Op.getOpcode() == TriCoreISD::CMPF ||
                             Op.getOpcode() == TriCoreISD::STRICT_CMPF))
    Known.Zero.setBitsFrom(6);
}

// QSEED.F has 6.75 correct bits, and each step doubles them.
SDValue TriCoreTargetLowering::getSqrtEstimate(SDValue Operand,
                                               SelectionDAG &DAG, int Enabled,
                                               int &RefinementSteps,
                                               bool &UseOneConstNR,
                                               bool Reciprocal) const {
  if (Operand.getValueType() != MVT::f32 || !isTypeLegal(MVT::f32))
    return SDValue();
  if (RefinementSteps == ReciprocalEstimate::Unspecified)
    RefinementSteps = 2;
  UseOneConstNR = false;
  return DAG.getNode(TriCoreISD::QSEED, SDLoc(Operand), MVT::f32, Operand);
}

// Find a 64-bit sum with a product of two 32-bit factors before the 64-bit type
// is split: MADD, MADD.U, MSUB and MSUB.U.
SDValue TriCoreTargetLowering::PerformDAGCombine(SDNode *N,
                                                 DAGCombinerInfo &DCI) const {
  if ((N->getOpcode() != ISD::ADD && N->getOpcode() != ISD::SUB) ||
      N->getValueType(0) != MVT::i64 || !DCI.isBeforeLegalize())
    return SDValue();
  SelectionDAG &DAG = DCI.DAG;
  bool IsSub = N->getOpcode() == ISD::SUB;
  SDValue Sum = N->getOperand(0), Product = N->getOperand(1);
  if (!IsSub && Product.getOpcode() != ISD::MUL)
    std::swap(Sum, Product);
  if (Product.getOpcode() != ISD::MUL || !Product.hasOneUse())
    return SDValue();

  SDValue A = Product.getOperand(0), B = Product.getOperand(1);
  unsigned Opcode;
  APInt High = APInt::getHighBitsSet(64, 32);
  if (DAG.ComputeNumSignBits(A) > 32 && DAG.ComputeNumSignBits(B) > 32)
    Opcode = IsSub ? TriCoreISD::MSUB64 : TriCoreISD::MADD64;
  else if (DAG.MaskedValueIsZero(A, High) && DAG.MaskedValueIsZero(B, High))
    Opcode = IsSub ? TriCoreISD::MSUBU64 : TriCoreISD::MADDU64;
  else
    return SDValue();

  SDLoc DL(N);
  auto [Lo, Hi] = DAG.SplitScalar(Sum, DL, MVT::i32, MVT::i32);
  SDValue Result =
      DAG.getNode(Opcode, DL, DAG.getVTList(MVT::i32, MVT::i32), Lo, Hi,
                  DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, A),
                  DAG.getNode(ISD::TRUNCATE, DL, MVT::i32, B));
  return DAG.getNode(ISD::BUILD_PAIR, DL, MVT::i64, Result, Result.getValue(1));
}

//===----------------------------------------------------------------------===//
// Atomic operations
//===----------------------------------------------------------------------===//

// SWAPMSK.W replaces any bits of a word, which covers an exchange, "and" and
// "or". Other operations are loops with CMPSWAP.W.
TargetLowering::AtomicExpansionKind
TriCoreTargetLowering::shouldExpandAtomicRMWInIR(
    const AtomicRMWInst *RMW) const {
  switch (RMW->getOperation()) {
  case AtomicRMWInst::Xchg:
  case AtomicRMWInst::And:
  case AtomicRMWInst::Or:
    return RMW->getType()->getPrimitiveSizeInBits() == 32
               ? AtomicExpansionKind::None
               : AtomicExpansionKind::MaskedIntrinsic;
  default:
    return AtomicExpansionKind::CmpXChg;
  }
}

// An exchange of 8 or 16 bits.
Value *TriCoreTargetLowering::emitMaskedAtomicRMWIntrinsic(
    IRBuilderBase &Builder, AtomicRMWInst *AI, Value *AlignedAddr, Value *Incr,
    Value *Mask, Value *ShiftAmt, AtomicOrdering Ord) const {
  assert(AI->getOperation() == AtomicRMWInst::Xchg && "unexpected operation");
  return Builder.CreateIntrinsic(Intrinsic::tricore_swapmsk_w,
                                 {AlignedAddr, Incr, Mask});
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

// LD.W and ST.W need halfword alignment outside of the peripheral space (volume
// 1, 2.2.1). A volatile word is one access. Others are split, because the
// address could be a peripheral one.
//
// Reference: TC-CG-005, TC-IR-006.
bool TriCoreTargetLowering::allowsMisalignedMemoryAccesses(
    EVT VT, unsigned, Align Alignment, MachineMemOperand::Flags Flags,
    unsigned *Fast) const {
  if (VT.getStoreSize() != 4 || VT.isVector() || Alignment < 2 ||
      !(Flags & MachineMemOperand::MOVolatile))
    return false;
  if (Fast)
    *Fast = 1;
  return true;
}

// The step of post-increment addressing is a constant of 10 bits.
//
// Plans: 13@plans/20270101_223954_array-loops-post-increment.md
bool TriCoreTargetLowering::getPostIndexedAddressParts(
    SDNode *N, SDNode *Op, SDValue &Base, SDValue &Offset,
    ISD::MemIndexedMode &AM, SelectionDAG &DAG) const {
  auto *Access = dyn_cast<LSBaseSDNode>(N);
  if (!Access || Op->getOpcode() != ISD::ADD ||
      Op->getOperand(0) != Access->getBasePtr())
    return false;
  auto *Step = dyn_cast<ConstantSDNode>(Op->getOperand(1));
  if (!Step || !isInt<10>(Step->getSExtValue()))
    return false;
  Base = Op->getOperand(0);
  Offset = Op->getOperand(1);
  AM = ISD::POST_INC;
  return true;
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
  // VT is Other for a clobber.
  bool HasSize = VT != MVT::Other;
  bool Is64 = HasSize && VT.getSizeInBits() == 64;
  if (Constraint == "d" || Constraint == "r")
    return {0, Is64 ? &TriCore::ERRegClass : &TriCore::DRRegClass};
  if (Constraint == "a" && !Is64)
    return {0, &TriCore::ARRegClass};
  if (Constraint == "a")
    return {0, nullptr};

  // The generic code does not find a pair, because no type of it is legal. A
  // clobber of a pair would then have no effect.
  for (const TargetRegisterClass *RC :
       {&TriCore::ERRegClass, &TriCore::PRRegClass})
    for (MCPhysReg Reg : *RC)
      if (Constraint.equals_insensitive(
              ("{" + StringRef(TriCoreInstPrinter::getRegisterName(Reg)) + "}")
                  .str())) {
        if (HasSize && (!Is64 || RC != &TriCore::ERRegClass))
          return {0, nullptr};
        return {Reg, RC};
      }

  auto [Reg, RC] =
      TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
  if (!Is64 || !Reg)
    return {Reg, RC};
  // A 64-bit value in {d4} is in the pair that begins there.
  if (TriCore::DRRegClass.contains(Reg))
    if (MCRegister Pair = TRI->getMatchingSuperReg(Reg, TriCore::sub_even,
                                                   &TriCore::ERRegClass))
      return {Pair, &TriCore::ERRegClass};
  return {0, nullptr};
}

// An operand of inline assembly with 64 bits is one register of the class ER.
// Without this, it would be two registers that are not always neighbors.
//
// Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md,
// "Operands"; TC-IR-008.
static bool isPairOperand(EVT VT, unsigned NumParts, MVT PartVT) {
  return NumParts == 1 && PartVT == MVT::Untyped && VT.getSizeInBits() == 64;
}

unsigned
TriCoreTargetLowering::getNumRegisters(LLVMContext &Context, EVT VT,
                                       std::optional<MVT> RegisterVT) const {
  if (RegisterVT && isPairOperand(VT, 1, *RegisterVT))
    return 1;
  return TargetLowering::getNumRegisters(Context, VT, RegisterVT);
}

bool TriCoreTargetLowering::splitValueIntoRegisterParts(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Val, SDValue *Parts,
    unsigned NumParts, MVT PartVT, std::optional<CallingConv::ID> CC) const {
  if (!isPairOperand(Val.getValueType(), NumParts, PartVT))
    return false;
  auto [Lo, Hi] =
      DAG.SplitScalar(DAG.getBitcast(MVT::i64, Val), DL, MVT::i32, MVT::i32);
  Parts[0] = getDataPair(DAG, DL, Lo, Hi);
  return true;
}

SDValue TriCoreTargetLowering::joinRegisterPartsIntoValue(
    SelectionDAG &DAG, const SDLoc &DL, const SDValue *Parts, unsigned NumParts,
    MVT PartVT, EVT ValueVT, std::optional<CallingConv::ID> CC) const {
  if (!isPairOperand(ValueVT, NumParts, PartVT))
    return SDValue();
  return DAG.getBitcast(ValueVT, splitDataPair(DAG, DL, Parts[0]));
}
