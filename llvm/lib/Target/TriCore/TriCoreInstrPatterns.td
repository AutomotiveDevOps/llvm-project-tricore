//===-- TriCoreInstrPatterns.td - Instruction selection ----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Patterns select 32-bit encodings only. TriCoreMCInstLower.cpp takes the
// 16-bit encoding when the registers and the immediate allow it.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Codegen: calling
// convention, frame lowering, selection, branch relaxation"; TC-CG-002.
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Nodes
//===----------------------------------------------------------------------===//

def SDT_TriCoreCall : SDTypeProfile<0, -1, [SDTCisVT<0, i32>]>;
def SDT_TriCoreCallSeqStart : SDCallSeqStart<[SDTCisVT<0, i32>,
                                              SDTCisVT<1, i32>]>;
def SDT_TriCoreCallSeqEnd : SDCallSeqEnd<[SDTCisVT<0, i32>, SDTCisVT<1, i32>]>;

def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_TriCoreCallSeqStart,
                           [SDNPHasChain, SDNPOutGlue]>;
def callseq_end : SDNode<"ISD::CALLSEQ_END", SDT_TriCoreCallSeqEnd,
                         [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

def tricore_call : SDNode<"TriCoreISD::CALL", SDT_TriCoreCall,
                          [SDNPHasChain, SDNPOutGlue, SDNPOptInGlue,
                           SDNPVariadic]>;
def tricore_ret : SDNode<"TriCoreISD::RET_GLUE", SDTNone,
                         [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;
// The upper and lower part of an address, "hi:symbol" and "lo:symbol".
def tricore_hi : SDNode<"TriCoreISD::HI", SDTIntUnaryOp>;
def tricore_lo : SDNode<"TriCoreISD::LO", SDTIntUnaryOp>;

// CMP.F sets one bit for each of less, equal, greater and unordered.
def SDT_TriCoreCmpF : SDTypeProfile<1, 2, [SDTCisVT<0, i32>, SDTCisVT<1, f32>,
                                           SDTCisSameAs<1, 2>]>;
def tricore_cmpf : SDNode<"TriCoreISD::CMPF", SDT_TriCoreCmpF>;
def tricore_strict_cmpf : SDNode<"TriCoreISD::STRICT_CMPF", SDT_TriCoreCmpF,
                                 [SDNPHasChain]>;
def tricore_any_cmpf : PatFrags<(ops node:$a, node:$b),
                                [(tricore_strict_cmpf node:$a, node:$b),
                                 (tricore_cmpf node:$a, node:$b)]>;
// An estimate of 1 / sqrt(x).
def tricore_qseed : SDNode<"TriCoreISD::QSEED", SDTFPUnaryOp>;

// Multiply and add with a 64-bit sum: low and high word of the sum, and the
// two factors.
def SDT_TriCoreMAC64 : SDTypeProfile<2, 4, [SDTCisVT<0, i32>, SDTCisVT<1, i32>,
                                            SDTCisVT<2, i32>, SDTCisVT<3, i32>,
                                            SDTCisVT<4, i32>,
                                            SDTCisVT<5, i32>]>;
def tricore_madd : SDNode<"TriCoreISD::MADD64", SDT_TriCoreMAC64>;
def tricore_maddu : SDNode<"TriCoreISD::MADDU64", SDT_TriCoreMAC64>;
def tricore_msub : SDNode<"TriCoreISD::MSUB64", SDT_TriCoreMAC64>;
def tricore_msubu : SDNode<"TriCoreISD::MSUBU64", SDT_TriCoreMAC64>;

//===----------------------------------------------------------------------===//
// Operands
//===----------------------------------------------------------------------===//

// A base register and a 16-bit offset.
def Addr : ComplexPattern<iPTR, 2, "selectAddr", [], []>;
// The address of a stack object.
def FrameAddr : ComplexPattern<iPTR, 2, "selectFrameAddr",
                               [frameindex, add, or], []>;

def NegImm : SDNodeXForm<imm, [{
  return CurDAG->getSignedTargetConstant(-N->getSExtValue(), SDLoc(N),
                                         MVT::i32);
}]>;
def PlusOne : SDNodeXForm<imm, [{
  return CurDAG->getSignedTargetConstant(N->getSExtValue() + 1, SDLoc(N),
                                         MVT::i32);
}]>;
def NotImm : SDNodeXForm<imm, [{
  return CurDAG->getTargetConstant(~N->getZExtValue() & 0xffffffff, SDLoc(N),
                                   MVT::i32);
}]>;
def Log2Imm : SDNodeXForm<imm, [{
  return CurDAG->getTargetConstant(Log2_32(N->getZExtValue()), SDLoc(N),
                                   MVT::i32);
}]>;
def Lo16 : SDNodeXForm<imm, [{
  return CurDAG->getSignedTargetConstant(SignExtend64<16>(N->getZExtValue()),
                                         SDLoc(N), MVT::i32);
}]>;
def Hi16 : SDNodeXForm<imm, [{
  return CurDAG->getTargetConstant(N->getZExtValue() >> 16 & 0xffff, SDLoc(N),
                                   MVT::i32);
}]>;
// The upper half for an instruction that adds the signed lower half.
def Hi16Adjusted : SDNodeXForm<imm, [{
  return CurDAG->getTargetConstant(
      (N->getZExtValue() + 0x8000) >> 16 & 0xffff, SDLoc(N), MVT::i32);
}]>;

def ImmS9 : ImmLeaf<i32, [{ return isInt<9>(Imm); }]>;
def ImmU9 : ImmLeaf<i32, [{ return isUInt<9>(Imm); }]>;
def ImmS16 : ImmLeaf<i32, [{ return isInt<16>(Imm); }]>;
def ImmU16 : ImmLeaf<i32, [{ return isUInt<16>(Imm); }]>;
def ImmS4 : ImmLeaf<i32, [{ return isInt<4>(Imm); }]>;
def ImmU4 : ImmLeaf<i32, [{ return isUInt<4>(Imm); }]>;
def ImmShift : ImmLeaf<i32, [{ return isUInt<5>(Imm); }]>;
def ImmHigh : ImmLeaf<i32, [{ return !(Imm & 0xffff); }]>;
def ImmNotU9 : ImmLeaf<i32, [{ return isUInt<9>(~Imm); }]>;
def ImmPow2 : ImmLeaf<i32, [{ return isPowerOf2_32(uint32_t(Imm)); }]>;
// Values whose successor fits, for "greater than" and "less than or equal".
def ImmS9Less1 : ImmLeaf<i32, [{ return isInt<9>(Imm + 1); }]>;
def ImmU9Less1 : ImmLeaf<i32, [{ return Imm >= 0 && isUInt<9>(Imm + 1); }]>;
def ImmS4Less1 : ImmLeaf<i32, [{ return isInt<4>(Imm + 1); }]>;
def ImmU4Less1 : ImmLeaf<i32, [{ return Imm >= 0 && isUInt<4>(Imm + 1); }]>;

//===----------------------------------------------------------------------===//
// Pseudo instructions
//===----------------------------------------------------------------------===//

let Defs = [A10], Uses = [A10] in {
def ADJCALLSTACKDOWN : TriCorePseudo<(outs), (ins i32imm:$size, i32imm:$pushed),
    [(callseq_start timm:$size, timm:$pushed)]>;
def ADJCALLSTACKUP : TriCorePseudo<(outs), (ins i32imm:$size, i32imm:$popped),
    [(callseq_end timm:$size, timm:$popped)]>;
}

// Calls and returns list the registers that carry values, so they need a
// variable number of operands. They become CALL, CALLI and RET.
let Size = 4, isCall = 1, Defs = [A11], Uses = [A10] in {
def PseudoCALL : TriCorePseudo<(outs), (ins i32imm:$callee, variable_ops)>;
def PseudoCALLI : TriCorePseudo<(outs), (ins AR:$callee, variable_ops),
                                [(tricore_call i32:$callee)]>;
}
def : Pat<(tricore_call (i32 tglobaladdr:$callee)),
          (PseudoCALL tglobaladdr:$callee)>;
def : Pat<(tricore_call (i32 texternalsym:$callee)),
          (PseudoCALL texternalsym:$callee)>;

let Size = 4, isReturn = 1, isTerminator = 1, isBarrier = 1, Uses = [A11] in
def PseudoRET : TriCorePseudo<(outs), (ins variable_ops), [(tricore_ret)]>;

//===----------------------------------------------------------------------===//
// Constants and addresses
//===----------------------------------------------------------------------===//

let AddedComplexity = 3 in
def : Pat<(i32 ImmS16:$i), (MOV_RLC_Di imm:$i)>;
let AddedComplexity = 2 in
def : Pat<(i32 ImmU16:$i), (MOV_U_RLC imm:$i)>;
let AddedComplexity = 1 in
def : Pat<(i32 ImmHigh:$i), (MOVH_RLC (Hi16 $i))>;
def : Pat<(i32 imm:$i), (ADDI_RLC (MOVH_RLC (Hi16Adjusted $i)), (Lo16 $i))>;

foreach node = [tglobaladdr, texternalsym, tblockaddress, tjumptable,
                tconstpool] in {
  def : Pat<(tricore_hi node:$a), (MOVH_A_RLC node:$a)>;
  def : Pat<(add i32:$b, (tricore_lo node:$a)), (LEA_BOL $b, node:$a)>;
}
def : Pat<(i32 (FrameAddr AR:$b, i32:$o)), (LEA_BOL AR:$b, $o)>;

//===----------------------------------------------------------------------===//
// Arithmetic and logic
//===----------------------------------------------------------------------===//

multiclass BinaryPat<SDPatternOperator op, Instruction rr, Instruction rc,
                     ImmLeaf leaf> {
  def : Pat<(op i32:$a, i32:$b), (rr $a, $b)>;
  def : Pat<(op i32:$a, leaf:$b), (rc $a, imm:$b)>;
}
defm : BinaryPat<add, ADD_RR, ADD_RC, ImmS9>;
defm : BinaryPat<addc, ADDX_RR, ADDX_RC, ImmS9>;
defm : BinaryPat<adde, ADDC_RR, ADDC_RC, ImmS9>;
defm : BinaryPat<and, AND_RR, AND_RC, ImmU9>;
defm : BinaryPat<or, OR_RR, OR_RC, ImmU9>;
defm : BinaryPat<xor, XOR_RR, XOR_RC, ImmU9>;
defm : BinaryPat<mul, MUL_RR2_DDD, MUL_RC_DDi, ImmS9>;
defm : BinaryPat<smin, MIN_RR, MIN_RC, ImmS9>;
defm : BinaryPat<smax, MAX_RR, MAX_RC, ImmS9>;
defm : BinaryPat<umin, MIN_U_RR, MIN_U_RC, ImmU9>;
defm : BinaryPat<umax, MAX_U_RR, MAX_U_RC, ImmU9>;

def : Pat<(add i32:$a, ImmS16:$b), (ADDI_RLC $a, imm:$b)>;
def : Pat<(add i32:$a, ImmHigh:$b), (ADDIH_RLC $a, (Hi16 $b))>;
def : Pat<(sub i32:$a, i32:$b), (SUB_RR $a, $b)>;
def : Pat<(sub ImmS9:$a, i32:$b), (RSUB_RC $b, imm:$a)>;
def : Pat<(subc i32:$a, i32:$b), (SUBX_RR $a, $b)>;
def : Pat<(sube i32:$a, i32:$b), (SUBC_RR $a, $b)>;
def : Pat<(abs i32:$a), (ABS_RR $a)>;

// Saturating arithmetic.
defm : BinaryPat<saddsat, ADDS_RR, ADDS_RC, ImmS9>;
defm : BinaryPat<uaddsat, ADDS_U_RR, ADDS_U_RC, ImmS9>;
def : Pat<(ssubsat i32:$a, i32:$b), (SUBS_RR $a, $b)>;
def : Pat<(ssubsat ImmS9:$a, i32:$b), (RSUBS_RC $b, imm:$a)>;
def : Pat<(usubsat i32:$a, i32:$b), (SUBS_U_RR $a, $b)>;
def : Pat<(sshlsat i32:$a, i32:$n), (SHAS_RR $a, $n)>;
def : Pat<(sshlsat i32:$a, ImmShift:$n), (SHAS_RC $a, imm:$n)>;
defm : BinaryPat<abds, ABSDIF_RR, ABSDIF_RC, ImmS9>;
def : Pat<(smin (smax i32:$a, -128), 127), (SAT_B_RR $a)>;
def : Pat<(smax (smin i32:$a, 127), -128), (SAT_B_RR $a)>;
def : Pat<(smin (smax i32:$a, -32768), 32767), (SAT_H_RR $a)>;
def : Pat<(smax (smin i32:$a, 32767), -32768), (SAT_H_RR $a)>;
def : Pat<(umin i32:$a, 65535), (SAT_HU_RR $a)>;

// Keep the multiplication when its result has another use.
def mul_su : PatFrag<(ops node:$a, node:$b), (mul node:$a, node:$b), [{
  return N->hasOneUse();
}]>;
def : Pat<(add i32:$d, (mul_su i32:$a, i32:$b)), (MADD_RRR2_DDDD $d, $a, $b)>;
def : Pat<(add i32:$d, (mul_su i32:$a, ImmS9:$b)),
          (MADD_RCR_DDDi $d, $a, imm:$b)>;
def : Pat<(sub i32:$d, (mul_su i32:$a, i32:$b)), (MSUB_RRR2_DDDD $d, $a, $b)>;

def : Pat<(and i32:$a, (not i32:$b)), (ANDN_RR $a, $b)>;
def : Pat<(and i32:$a, ImmNotU9:$b), (ANDN_RC $a, (NotImm $b))>;
def : Pat<(or i32:$a, (not i32:$b)), (ORN_RR $a, $b)>;
def : Pat<(or i32:$a, ImmNotU9:$b), (ORN_RC $a, (NotImm $b))>;
def : Pat<(not i32:$a), (NOR_RC $a, 0)>;
def : Pat<(not (and i32:$a, i32:$b)), (NAND_RR $a, $b)>;
def : Pat<(not (or i32:$a, i32:$b)), (NOR_RR $a, $b)>;
def : Pat<(not (xor i32:$a, i32:$b)), (XNOR_RR $a, $b)>;

//===----------------------------------------------------------------------===//
// Shifts and bit fields
//===----------------------------------------------------------------------===//

// SH and SHA take the shift count modulo 64 as a signed number. A negative
// count shifts to the right.
def : Pat<(shl i32:$a, i32:$n), (SH_RR $a, $n)>;
def : Pat<(shl i32:$a, ImmShift:$n), (SH_RC $a, imm:$n)>;
def : Pat<(srl i32:$a, i32:$n), (SH_RR $a, (RSUB_RC $n, 0))>;
def : Pat<(srl i32:$a, ImmShift:$n), (SH_RC $a, (NegImm $n))>;
def : Pat<(sra i32:$a, i32:$n), (SHA_RR $a, (RSUB_RC $n, 0))>;
def : Pat<(sra i32:$a, ImmShift:$n), (SHA_RC $a, (NegImm $n))>;
def : Pat<(srl i32:$a, (ineg i32:$n)), (SH_RR $a, $n)>;
def : Pat<(sra i32:$a, (ineg i32:$n)), (SHA_RR $a, $n)>;

// The result of DEXTR is undefined for a count above 31.
def : Pat<(rotl i32:$a, ImmShift:$n), (DEXTR_RRPW $a, $a, imm:$n)>;
def : Pat<(rotl i32:$a, i32:$n), (DEXTR_RRRR $a, $a, (AND_RC $n, 31))>;
def : Pat<(fshl i32:$a, i32:$b, ImmShift:$n), (DEXTR_RRPW $a, $b, imm:$n)>;
def : Pat<(fshl i32:$a, i32:$b, i32:$n),
          (DEXTR_RRRR $a, $b, (AND_RC $n, 31))>;

def : Pat<(sext_inreg i32:$a, i1), (EXTR_RRPW $a, 0, 1)>;
def : Pat<(sext_inreg i32:$a, i8), (EXTR_RRPW $a, 0, 8)>;
def : Pat<(sext_inreg i32:$a, i16), (EXTR_RRPW $a, 0, 16)>;

def : Pat<(ctlz i32:$a), (CLZ_RR $a)>;
def : Pat<(ctpop i32:$a), (POPCNT_W_RR $a)>;
def : Pat<(bswap i32:$a), (SHUFFLE_RC $a, 0x1b)>;
def : Pat<(bitreverse i32:$a), (SHUFFLE_RC $a, 0x11b)>;

//===----------------------------------------------------------------------===//
// Comparison and selection
//===----------------------------------------------------------------------===//

def : Pat<(setcc i32:$a, i32:$b, SETEQ), (EQ_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmS9:$b, SETEQ), (EQ_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETNE), (NE_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmS9:$b, SETNE), (NE_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETLT), (LT_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmS9:$b, SETLT), (LT_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETGE), (GE_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmS9:$b, SETGE), (GE_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETULT), (LT_U_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmU9:$b, SETULT), (LT_U_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETUGE), (GE_U_RR $a, $b)>;
def : Pat<(setcc i32:$a, ImmU9:$b, SETUGE), (GE_U_RC $a, imm:$b)>;
def : Pat<(setcc i32:$a, i32:$b, SETGT), (LT_RR $b, $a)>;
def : Pat<(setcc i32:$a, ImmS9Less1:$b, SETGT), (GE_RC $a, (PlusOne $b))>;
def : Pat<(setcc i32:$a, i32:$b, SETLE), (GE_RR $b, $a)>;
def : Pat<(setcc i32:$a, ImmS9Less1:$b, SETLE), (LT_RC $a, (PlusOne $b))>;
def : Pat<(setcc i32:$a, i32:$b, SETUGT), (LT_U_RR $b, $a)>;
def : Pat<(setcc i32:$a, ImmU9Less1:$b, SETUGT), (GE_U_RC $a, (PlusOne $b))>;
def : Pat<(setcc i32:$a, i32:$b, SETULE), (GE_U_RR $b, $a)>;
def : Pat<(setcc i32:$a, ImmU9Less1:$b, SETULE), (LT_U_RC $a, (PlusOne $b))>;

def : Pat<(select i32:$d, i32:$a, i32:$b), (SEL_RRR $d, $a, $b)>;
def : Pat<(select i32:$d, i32:$a, ImmS9:$b), (SEL_RCR $d, $a, imm:$b)>;
def : Pat<(select i32:$d, ImmS9:$a, i32:$b), (SELN_RCR $d, $b, imm:$a)>;

//===----------------------------------------------------------------------===//
// Floating point
//===----------------------------------------------------------------------===//

// One bit of a word, moved to bit 0. SEL tests all the bits, so it does not
// need the shift.
def OneBit : PatFrag<(ops node:$x, node:$m),
                     (srl (and node:$x, node:$m), (i32 imm)), [{
  auto *Mask = dyn_cast<ConstantSDNode>(N->getOperand(0).getOperand(1));
  return Mask && isUInt<9>(Mask->getZExtValue()) &&
         isPowerOf2_64(Mask->getZExtValue()) &&
         Mask->getAPIntValue().logBase2() == N->getConstantOperandVal(1);
}]>;

// Reference: plans/20270101_020043_tricore-llvm-backend.md, "DSP, FPU and atomic
// operations"; TC-EXT-002, TC-EXT-004. Architecture manual volume 2, 3.2.
let Predicates = [HasFPU] in {
def : Pat<(any_fadd f32:$a, f32:$b), (ADD_F_RRR $a, $b)>;
def : Pat<(any_fsub f32:$a, f32:$b), (SUB_F_RRR $a, $b)>;
def : Pat<(any_fmul f32:$a, f32:$b), (MUL_F_RR $a, $b)>;
def : Pat<(any_fdiv f32:$a, f32:$b), (DIV_F_RR $a, $b)>;
// Both instructions round once.
def : Pat<(any_fma f32:$a, f32:$b, f32:$d), (MADD_F_RRR $d, $a, $b)>;
def : Pat<(any_fma (fneg f32:$a), f32:$b, f32:$d), (MSUB_F_RRR $d, $a, $b)>;
def : Pat<(any_fma f32:$a, (fneg f32:$b), f32:$d), (MSUB_F_RRR $d, $a, $b)>;

// Operations on the sign bit.
def : Pat<(f32 (fneg f32:$a)), (ADDIH_RLC $a, 0x8000)>;
def : Pat<(f32 (fabs f32:$a)), (INSERT_RCPW $a, 0, 31, 1)>;
def : Pat<(f32 (fneg (fabs f32:$a))), (INSERT_RCPW $a, 1, 31, 1)>;
def : Pat<(f32 (fcopysign f32:$a, f32:$b)), (INS_T_BIT $a, 31, $b, 31)>;

def : Pat<(i32 (any_fp_to_sint f32:$a)), (FTOIZ_RR $a)>;
def : Pat<(i32 (any_fp_to_uint f32:$a)), (FTOUZ_RR $a)>;
// The instructions saturate, and they give 0 for a NaN.
def : Pat<(i32 (fp_to_sint_sat f32:$a, i32)), (FTOIZ_RR $a)>;
def : Pat<(i32 (fp_to_uint_sat f32:$a, i32)), (FTOUZ_RR $a)>;
def : Pat<(i32 (any_lrint f32:$a)), (FTOI_RR $a)>;
def : Pat<(f32 (any_sint_to_fp i32:$a)), (ITOF_RR $a)>;
def : Pat<(f32 (any_uint_to_fp i32:$a)), (UTOF_RR $a)>;
def : Pat<(f32 (any_f16_to_fp i32:$a)), (HPTOF_RR $a)>;
def : Pat<(i32 (any_fp_to_f16 f32:$a)), (FTOHP_RR $a)>;

def : Pat<(tricore_any_cmpf f32:$a, f32:$b), (CMP_F_RR $a, $b)>;
def : Pat<(f32 (tricore_qseed f32:$a)), (QSEED_F_RR $a)>;

def : Pat<(f32 (select i32:$d, f32:$a, f32:$b)), (SEL_RRR $d, $a, $b)>;
def : Pat<(f32 (select (OneBit i32:$d, imm:$m), f32:$a, f32:$b)),
          (SEL_RRR (AND_RC $d, imm:$m), $a, $b)>;
def : Pat<(f32 (bitconvert i32:$a)), (COPY_TO_REGCLASS $a, DR)>;
def : Pat<(i32 (bitconvert f32:$a)), (COPY_TO_REGCLASS $a, DR)>;
def : Pat<(f32 (load (Addr AR:$b, i32:$o))), (LD_W_BOL AR:$b, $o)>;
def : Pat<(store f32:$v, (Addr AR:$b, i32:$o)), (ST_W_BOL AR:$b, $o, $v)>;
}

//===----------------------------------------------------------------------===//
// Branches
//===----------------------------------------------------------------------===//

def : Pat<(br bb:$t), (J_B bb:$t)>;
def : Pat<(brind i32:$a), (JI_RR $a)>;

def : Pat<(brcc SETEQ, i32:$a, i32:$b, bb:$t), (JEQ_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETEQ, i32:$a, ImmS4:$b, bb:$t),
          (JEQ_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETNE, i32:$a, i32:$b, bb:$t), (JNE_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETNE, i32:$a, ImmS4:$b, bb:$t),
          (JNE_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETLT, i32:$a, i32:$b, bb:$t), (JLT_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETLT, i32:$a, ImmS4:$b, bb:$t),
          (JLT_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETGE, i32:$a, i32:$b, bb:$t), (JGE_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETGE, i32:$a, ImmS4:$b, bb:$t),
          (JGE_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETULT, i32:$a, i32:$b, bb:$t), (JLT_U_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETULT, i32:$a, ImmU4:$b, bb:$t),
          (JLT_U_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETUGE, i32:$a, i32:$b, bb:$t), (JGE_U_BRR $a, $b, bb:$t)>;
def : Pat<(brcc SETUGE, i32:$a, ImmU4:$b, bb:$t),
          (JGE_U_BRC $a, imm:$b, bb:$t)>;
def : Pat<(brcc SETGT, i32:$a, i32:$b, bb:$t), (JLT_BRR $b, $a, bb:$t)>;
def : Pat<(brcc SETGT, i32:$a, ImmS4Less1:$b, bb:$t),
          (JGE_BRC $a, (PlusOne $b), bb:$t)>;
def : Pat<(brcc SETLE, i32:$a, i32:$b, bb:$t), (JGE_BRR $b, $a, bb:$t)>;
def : Pat<(brcc SETLE, i32:$a, ImmS4Less1:$b, bb:$t),
          (JLT_BRC $a, (PlusOne $b), bb:$t)>;
def : Pat<(brcc SETUGT, i32:$a, i32:$b, bb:$t), (JLT_U_BRR $b, $a, bb:$t)>;
def : Pat<(brcc SETUGT, i32:$a, ImmU4Less1:$b, bb:$t),
          (JGE_U_BRC $a, (PlusOne $b), bb:$t)>;
def : Pat<(brcc SETULE, i32:$a, i32:$b, bb:$t), (JGE_U_BRR $b, $a, bb:$t)>;
def : Pat<(brcc SETULE, i32:$a, ImmU4Less1:$b, bb:$t),
          (JLT_U_BRC $a, (PlusOne $b), bb:$t)>;

let AddedComplexity = 10 in {
def : Pat<(brcc SETEQ, (and i32:$a, ImmPow2:$n), 0, bb:$t),
          (JZ_T_BRN $a, (Log2Imm $n), bb:$t)>;
def : Pat<(brcc SETNE, (and i32:$a, ImmPow2:$n), 0, bb:$t),
          (JNZ_T_BRN $a, (Log2Imm $n), bb:$t)>;
}

//===----------------------------------------------------------------------===//
// Memory
//===----------------------------------------------------------------------===//

multiclass LoadPat<SDPatternOperator load, Instruction inst> {
  def : Pat<(i32 (load (Addr AR:$b, i32:$o))), (inst AR:$b, $o)>;
}
defm : LoadPat<load, LD_W_BOL>;
defm : LoadPat<sextloadi8, LD_B_BOL>;
defm : LoadPat<zextloadi8, LD_BU_BOL>;
defm : LoadPat<extloadi8, LD_BU_BOL>;
defm : LoadPat<sextloadi16, LD_H_BOL>;
defm : LoadPat<zextloadi16, LD_HU_BOL>;
defm : LoadPat<extloadi16, LD_HU_BOL>;

multiclass StorePat<SDPatternOperator store, Instruction inst> {
  def : Pat<(store i32:$v, (Addr AR:$b, i32:$o)), (inst AR:$b, $o, $v)>;
}
defm : StorePat<store, ST_W_BOL>;
defm : StorePat<truncstorei8, ST_B_BOL>;
defm : StorePat<truncstorei16, ST_H_BOL>;

// Atomic accesses up to one word. AtomicExpand puts the fences around them, and
// TriCoreISelDAGToDAG.cpp selects the operations that read and write.
defm : LoadPat<atomic_load_sext_8, LD_B_BOL>;
defm : LoadPat<atomic_load_azext_8, LD_BU_BOL>;
defm : LoadPat<atomic_load_sext_16, LD_H_BOL>;
defm : LoadPat<atomic_load_azext_16, LD_HU_BOL>;
defm : LoadPat<atomic_load_nonext_32, LD_W_BOL>;
defm : StorePat<atomic_store_8, ST_B_BOL>;
defm : StorePat<atomic_store_16, ST_H_BOL>;
defm : StorePat<atomic_store_32, ST_W_BOL>;

// Reference: architecture manual volume 2, page 3-87. DSYNC waits for all
// earlier accesses, which is enough for every ordering.
def : Pat<(atomic_fence timm, timm), (DSYNC_SYS)>;
def : Pat<(debugtrap), (DEBUG_SYS)>;


//===----------------------------------------------------------------------===//
// Intrinsics
//===----------------------------------------------------------------------===//

// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-EXT-007.
def : Pat<(int_tricore_mfcr timm:$cr), (MFCR_RLC timm:$cr)>;
def : Pat<(int_tricore_mtcr timm:$cr, i32:$value),
          (MTCR_RLC timm:$cr, $value)>;
def : Pat<(int_tricore_dsync), (DSYNC_SYS)>;
def : Pat<(int_tricore_isync), (ISYNC_SYS)>;
def : Pat<(int_tricore_enable), (ENABLE_SYS)>;
def : Pat<(i32 (int_tricore_disable)), (DISABLE_SYS_D)>;
def : Pat<(int_tricore_restore i32:$state), (RESTORE_SYS $state)>;
def : Pat<(int_tricore_debug), (DEBUG_SYS)>;
def : Pat<(int_tricore_nop), (NOP_SYS)>;
def : Pat<(int_tricore_wait), (WAIT_SYS)>;
def : Pat<(int_tricore_updfl i32:$value), (UPDFL_RR $value)>;

def : Pat<(int_tricore_crc32_b i32:$crc, i32:$data), (CRC32_B_RR $crc, $data)>;
def : Pat<(int_tricore_crc32b_w i32:$crc, i32:$data),
          (CRC32B_W_RR $crc, $data)>;
def : Pat<(int_tricore_crc32l_w i32:$crc, i32:$data),
          (CRC32L_W_RR $crc, $data)>;
def : Pat<(int_tricore_parity i32:$value), (PARITY_RR $value)>;

// The trap saves the upper context only, so the handler can change the lower
// one (EABI v2.9, 2.2.1). This is SYSCALL with the registers of a call.
let isCodeGenOnly = 1, hasSideEffects = 1, mayLoad = 1, mayStore = 1,
    Defs = [D0, D1, D2, D3, D4, D5, D6, D7, A2, A3, A4, A5, A6, A7, A11] in
def SYSCALL_trap : FormatRC<0xAD, 0x04,
    (outs), (ins uimm9:$const9), "syscall", "$const9"> {
  let c = 0;
  let a = 0;
  let Pattern = [(int_tricore_syscall timm:$const9)];
}
