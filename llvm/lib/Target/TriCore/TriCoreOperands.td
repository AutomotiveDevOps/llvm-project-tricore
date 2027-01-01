//===-- TriCoreOperands.td - TriCore operands --*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An immediate is written in assembly and held in MCInst as its real value.
// The encoder removes the bias and the scale, and the decoder puts them back.
//
// Reference: architecture manual volume 2 (V1.2.2), 1.2.3 Table 7.
//
//===----------------------------------------------------------------------===//

class TriCoreAsmOperand<string name, string diag, string render = "addImmOperands",
                        string predicate = "is" # name> : AsmOperandClass {
  let Name = name;
  let PredicateMethod = predicate;
  let RenderMethod = render;
  let DiagnosticString = diag;
}

// value = field * Scale + Bias
class TriCoreImm<string name, bit signed, int width, int scale = 1,
                 int bias = 0, string specifiers = "NoSpecifiers",
                 string fixup = "NoFixup"> : Operand<i32> {
  defvar args = !if(signed, "true", "false") # ", " # width # ", " # scale #
                ", " # bias;
  defvar lo = !if(signed, !sub(0, !shl(1, !sub(width, 1))), 0);
  defvar hi = !if(signed, !sub(!shl(1, !sub(width, 1)), 1),
                  !sub(!shl(1, width), 1));
  let ParserMatchClass = TriCoreAsmOperand<name,
      "expected an immediate in the range [" # !add(!mul(lo, scale), bias) #
      ", " # !add(!mul(hi, scale), bias) # "]" #
      !if(!eq(scale, 1), "", " that is a multiple of " # scale),
      "addImmOperands",
      "isScaledImm<" # args # ", " # specifiers # ">">;
  let EncoderMethod = "encodeImm<" # args # ", TriCore::" # fixup # ">";
  let DecoderMethod = "decodeImm<" # args # ">";
  let PrintMethod = "printImm";
  let OperandType = "OPERAND_IMMEDIATE";
}

foreach w = [4, 9] in
  def simm#w : TriCoreImm<"SImm"#w, 1, w>;
foreach w = [1, 2, 3, 4, 5, 8, 9] in
  def uimm#w : TriCoreImm<"UImm"#w, 0, w>;
def uimm4x2 : TriCoreImm<"UImm4x2", 0, 4, 2>;
def uimm4x4 : TriCoreImm<"UImm4x4", 0, 4, 4>;
def uimm8x4 : TriCoreImm<"UImm8x4", 0, 8, 4>;

// 16-bit immediates accept hi:symbol and lo:symbol.
def simm16 : TriCoreImm<"SImm16", 1, 16, 1, 0, "HiLo", "fixup_tricore_lo">;
def uimm16 : TriCoreImm<"UImm16", 0, 16, 1, 0, "HiLo", "fixup_tricore_lo">;

// Offsets of the base + offset modes. lo: is for an address built with hi:,
// and sm: is the offset of a small data symbol from its base register.
def off10 : TriCoreImm<"Off10", 1, 10>;
def off10sm : TriCoreImm<"Off10Small", 1, 10, 1, 0, "Small",
                         "fixup_tricore_10sm">;
def off16 : TriCoreImm<"Off16", 1, 16, 1, 0, "LoSmall", "fixup_tricore_lo2">;

// Nine bits without a sign. GNU as accepts the signed spelling as well.
def bits9 : TriCoreImm<"UBits9", 0, 9> {
  let ParserMatchClass = TriCoreAsmOperand<"Bits9",
      "expected an immediate in the range [-256, 511]", "addBits9Operands">;
}

// The multiply shift field has two bits, but only 0 and 1 are valid.
def mulshift : TriCoreImm<"MulShift", 0, 1> {
  let DecoderMethod = "decodeMulShift";
}

// 18-bit absolute address: bits 31-28 and 13-0. Bits 27-14 are zero.
def abs18 : Operand<i32> {
  let ParserMatchClass = TriCoreAsmOperand<"Abs18",
      "expected a symbol, or an address in the first " #
      "16 KiB of a segment">;
  let EncoderMethod = "encodeAbs18";
  let DecoderMethod = "decodeAbs18";
  let PrintMethod = "printAddress";
  let OperandType = "OPERAND_MEMORY";
}

// LHA loads the upper 18 bits of an address.
def abs18h : Operand<i32> {
  let ParserMatchClass = TriCoreAsmOperand<"Abs18High",
      "expected an address whose lower 14 bits are zero">;
  let EncoderMethod = "encodeAbs18High";
  let DecoderMethod = "decodeAbs18High";
  let PrintMethod = "printAddress";
}

// 24-bit absolute branch target: bits 31-28 and 20-1.
def abs24 : Operand<OtherVT> {
  let ParserMatchClass = TriCoreAsmOperand<"Abs24",
      "expected a symbol, or an even address in the first " #
      "2 MiB of a segment">;
  let EncoderMethod = "encodeAbs24";
  let DecoderMethod = "decodeAbs24";
  let PrintMethod = "printAddress";
}

// A PC-relative target is a symbol, or an absolute address as in GNU as. In
// MCInst an immediate is the distance from the instruction.
class TriCoreTarget<string name, bit signed, int width, int bias = 0,
                    string predicate = "isBranchTarget"> : Operand<OtherVT> {
  let ParserMatchClass = TriCoreAsmOperand<name,
      "expected a branch target",
      "addTargetOperands",
      predicate>;
  defvar args = !if(signed, "true", "false") # ", " # width # ", 2, " # bias;
  let EncoderMethod = "encodeImm<" # args # ", TriCore::fixup_tricore_" #
                      !tolower(name) # ">";
  let DecoderMethod = "decodeImm<" # args # ">";
  let PrintMethod = "printBranchTarget";
  let OperandType = "OPERAND_PCREL";
}

def disp24 : TriCoreTarget<"Rel24", 1, 24>;
def disp15 : TriCoreTarget<"Rel15", 1, 15>;
def disp8 : TriCoreTarget<"Rel8", 1, 8>;
def disp4 : TriCoreTarget<"Rel4", 0, 4>;
// JEQ and JNE have a second encoding that reaches 32 to 62 bytes. It differs in
// bit 7 only, and the fixup selects it.
def disp4near : TriCoreTarget<"Rel5", 0, 4>;
def disp4far : TriCoreTarget<"Rel4Far", 0, 4, 32, "isFarBranchTarget">;
def disp4loop : TriCoreTarget<"Rel4Loop", 0, 4, -32>;

// GNU tools write an address register pair as its even register.
def PairOp : RegisterOperand<PR, "printAddrPair"> {
  let ParserMatchClass = TriCoreAsmOperand<"AddrPair",
      "expected an even address register",
      "addAddrPairOperands">;
}
