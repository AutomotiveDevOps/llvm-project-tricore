//===-- TriCoreAsmParser.cpp - TriCore assembly parser --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreFixupKinds.h"
#include "MCTargetDesc/TriCoreInstPrinter.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TargetInfo/TriCoreTargetInfo.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/StringTable.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCParser/AsmLexer.h"
#include "llvm/MC/MCParser/MCParsedAsmOperand.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-asm-parser"

// The table of TriCoreCoreRegisters.td.
namespace llvm::TriCoreCoreRegister {
struct CoreRegister {
  StringTable::Offset Name;
  uint16_t Address;
};
#define GET_CoreRegisters_DECL
#define GET_CoreRegisters_IMPL
#include "TriCoreGenSearchableTables.inc"
} // namespace llvm::TriCoreCoreRegister

namespace {

// Specifiers that an operand accepts in front of a symbol.
enum SpecifierSet { NoSpecifiers, HiLo, LoSmall, Small };

class TriCoreAsmParser : public MCTargetAsmParser {
  // The variants of TriCore.td.
  enum Variant { Short, Wide };
  // Set by .code16 and .code32 for the next instruction only.
  std::optional<Variant> ForcedWidth;
  bool ReportedMissingCPU = false;

#define GET_ASSEMBLER_HEADER
#include "TriCoreGenAsmMatcher.inc"

  bool parseInstruction(ParseInstructionInfo &Info, StringRef Name,
                        SMLoc NameLoc, OperandVector &Operands) override;
  bool matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                               OperandVector &Operands, MCStreamer &Out,
                               uint64_t &ErrorInfo,
                               bool MatchingInlineAsm) override;
  bool parseRegister(MCRegister &Reg, SMLoc &StartLoc, SMLoc &EndLoc) override;
  ParseStatus tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                               SMLoc &EndLoc) override;
  ParseStatus parseDirective(AsmToken DirectiveID) override;

  MCRegister matchRegister(StringRef Name) const;
  bool parseOperand(OperandVector &Operands);
  bool parseMemory(OperandVector &Operands);
  bool parseRegisterOperand(OperandVector &Operands);
  bool parseCoreRegister(OperandVector &Operands);
  bool parseImmediate(OperandVector &Operands);
  SMLoc getLoc() { return getTok().getLoc(); }
  const MCRegisterInfo &getRegInfo() {
    return *getContext().getRegisterInfo();
  }

public:
  enum TriCoreMatchResultTy {
    Match_Dummy = FIRST_TARGET_MATCH_RESULT_TY,
#define GET_OPERAND_DIAGNOSTIC_TYPES
#include "TriCoreGenAsmMatcher.inc"
  };

  TriCoreAsmParser(const MCSubtargetInfo &STI, MCAsmParser &Parser,
                   const MCInstrInfo &MII)
      : MCTargetAsmParser(STI, MII) {
    MCAsmParserExtension::Initialize(Parser);
    Parser.addAliasForDirective(".half", ".2byte");
    Parser.addAliasForDirective(".hword", ".2byte");
    Parser.addAliasForDirective(".word", ".4byte");
    setAvailableFeatures(ComputeAvailableFeatures(STI.getFeatureBits()));
  }
};

class TriCoreOperand : public MCParsedAsmOperand {
  enum KindTy { Token, Register, Immediate } Kind;
  SMLoc Start, End;
  StringRef Tok;
  MCRegister Reg;
  // The address register pair that starts at Reg, if there is one.
  MCRegister Pair;
  const MCExpr *Expr = nullptr;
  // The offset after a base register may be left out.
  bool IsOffset = false;

  TriCoreOperand(KindTy Kind, SMLoc S, SMLoc E)
      : Kind(Kind), Start(S), End(E) {}

  const MCSpecifierExpr *getSpecifierExpr() const {
    return dyn_cast<MCSpecifierExpr>(Expr);
  }

  std::optional<int64_t> getConstant() const {
    int64_t Value;
    if (Kind == Immediate && !getSpecifierExpr() &&
        Expr->evaluateAsAbsolute(Value))
      return Value;
    return std::nullopt;
  }

public:
  static std::unique_ptr<TriCoreOperand> createToken(StringRef Str, SMLoc S) {
    std::unique_ptr<TriCoreOperand> Op(new TriCoreOperand(Token, S, S));
    Op->Tok = Str;
    return Op;
  }
  static std::unique_ptr<TriCoreOperand>
  createReg(MCRegister Reg, MCRegister Pair, SMLoc S, SMLoc E) {
    std::unique_ptr<TriCoreOperand> Op(new TriCoreOperand(Register, S, E));
    Op->Reg = Reg;
    Op->Pair = Pair;
    return Op;
  }
  static std::unique_ptr<TriCoreOperand> createImm(const MCExpr *Expr, SMLoc S,
                                                   SMLoc E,
                                                   bool IsOffset = false) {
    std::unique_ptr<TriCoreOperand> Op(new TriCoreOperand(Immediate, S, E));
    Op->Expr = Expr;
    Op->IsOffset = IsOffset;
    return Op;
  }
  std::unique_ptr<TriCoreOperand> clone() const {
    return std::make_unique<TriCoreOperand>(*this);
  }

  bool isToken() const override { return Kind == Token; }
  bool isReg() const override { return Kind == Register; }
  bool isImm() const override { return Kind == Immediate; }
  bool isMem() const override { return false; }
  bool isOffset() const { return IsOffset; }
  bool isConstant(int64_t Value) const {
    std::optional<int64_t> C = getConstant();
    return C && *C == Value;
  }

  StringRef getToken() const {
    assert(isToken());
    return Tok;
  }
  MCRegister getReg() const override {
    assert(isReg());
    return Reg;
  }
  SMLoc getStartLoc() const override { return Start; }
  SMLoc getEndLoc() const override { return End; }

  void print(raw_ostream &OS, const MCAsmInfo &MAI) const override {
    if (isToken())
      OS << Tok;
    else if (isReg())
      OS << '%' << TriCoreInstPrinter::getRegisterName(Reg);
    else
      MAI.printExpr(OS, *Expr);
  }

  template <bool Signed, unsigned Width, int Scale, int Bias, SpecifierSet Set>
  bool isScaledImm() const {
    if (!isImm())
      return false;
    if (const MCSpecifierExpr *E = getSpecifierExpr()) {
      switch (E->getSpecifier()) {
      case TriCore::S_HI:
        return Set == HiLo;
      case TriCore::S_LO:
        return Set == HiLo || Set == LoSmall;
      case TriCore::S_SM:
        return Set == Small || Set == LoSmall;
      }
      return false;
    }
    std::optional<int64_t> C = getConstant();
    if (!C || (*C - Bias) % Scale)
      return false;
    int64_t Field = (*C - Bias) / Scale;
    return Signed ? isInt<Width>(Field) : Field >= 0 && isUInt<Width>(Field);
  }

  bool isBits9() const {
    std::optional<int64_t> C = getConstant();
    return C && *C >= -256 && *C <= 511;
  }

  // An address operand takes a symbol, or a constant without other bits.
  bool isAddress(uint32_t ZeroBits) const {
    if (!isImm() || getSpecifierExpr())
      return false;
    std::optional<int64_t> C = getConstant();
    return !C || ((isUInt<32>(*C) || isInt<32>(*C)) &&
                  !(static_cast<uint32_t>(*C) & ZeroBits));
  }
  bool isAbs18() const { return isAddress(0x0fffc000); }
  bool isAbs24() const { return isAddress(0x0fe00001); }
  bool isAbs18High() const { return getConstant() && isAddress(0x3fff); }
  bool isBranchTarget() const { return isImm() && !getSpecifierExpr(); }
  // Relaxation selects this form. It is never the first choice.
  bool isFarBranchTarget() const { return false; }
  bool isAddrPair() const { return isReg() && Pair; }

  void addRegOperands(MCInst &MI, unsigned N) const {
    assert(N == 1);
    MI.addOperand(MCOperand::createReg(Reg));
  }
  void addAddrPairOperands(MCInst &MI, unsigned N) const {
    assert(N == 1);
    MI.addOperand(MCOperand::createReg(Pair));
  }
  void addImmOperands(MCInst &MI, unsigned N) const {
    assert(N == 1);
    if (std::optional<int64_t> C = getConstant())
      MI.addOperand(MCOperand::createImm(*C));
    else
      MI.addOperand(MCOperand::createExpr(Expr));
  }
  void addBits9Operands(MCInst &MI, unsigned N) const {
    assert(N == 1);
    MI.addOperand(MCOperand::createImm(*getConstant() & 0x1ff));
  }
  // A constant target is an absolute address, so it stays an expression.
  void addTargetOperands(MCInst &MI, unsigned N) const {
    assert(N == 1);
    MI.addOperand(MCOperand::createExpr(Expr));
  }
};

} // namespace

#define GET_REGISTER_MATCHER
#define GET_MATCHER_IMPLEMENTATION
#include "TriCoreGenAsmMatcher.inc"

MCRegister TriCoreAsmParser::matchRegister(StringRef Name) const {
  std::string Lower = Name.lower();
  if (Lower == "a10")
    return TriCore::A10;
  return MatchRegisterName(Lower);
}

ParseStatus TriCoreAsmParser::tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                               SMLoc &EndLoc) {
  StartLoc = getLoc();
  if (getTok().isNot(AsmToken::Percent))
    return ParseStatus::NoMatch;
  AsmToken Name = getLexer().peekTok();
  if (Name.isNot(AsmToken::Identifier))
    return ParseStatus::NoMatch;
  Reg = matchRegister(Name.getString());
  if (!Reg)
    return ParseStatus::NoMatch;
  Lex();
  EndLoc = getTok().getEndLoc();
  Lex();
  return ParseStatus::Success;
}

bool TriCoreAsmParser::parseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                     SMLoc &EndLoc) {
  if (!tryParseRegister(Reg, StartLoc, EndLoc).isSuccess())
    return Error(StartLoc, "invalid register name");
  return false;
}

// Parse %d4, a half-word operand such as %d4ul, or a pair as in the manual,
// %d4/%d5.
bool TriCoreAsmParser::parseRegisterOperand(OperandVector &Operands) {
  SMLoc S = getLoc(), E;
  StringRef Half;
  MCRegister Reg;
  if (!tryParseRegister(Reg, S, E).isSuccess()) {
    if (getTok().isNot(AsmToken::Percent))
      return Error(S, "expected a register");
    Lex();
    StringRef Name = getTok().getString();
    StringRef Base = Name.rtrim("uUlL");
    Half = Name.drop_front(Base.size());
    if (getTok().isNot(AsmToken::Identifier) || Half.empty() ||
        Half.size() > 2 || !(Reg = matchRegister(Base)))
      return Error(S, "invalid register name");
    E = getTok().getEndLoc();
    Lex();
  }

  const MCRegisterInfo &MRI = getRegInfo();
  auto FindPair = [&](const MCRegisterClass &RC, MCRegister Even) {
    return MRI.getMatchingSuperReg(Even, TriCore::sub_even, &RC);
  };
  const MCRegisterClass &PR = MRI.getRegClass(TriCore::PRRegClassID);
  MCRegister Pair = FindPair(PR, Reg);

  if (Half.empty() && getTok().is(AsmToken::Slash)) {
    Lex();
    MCRegister Odd;
    SMLoc OddLoc;
    if (parseRegister(Odd, OddLoc, E))
      return true;
    MCRegister DataPair =
        FindPair(MRI.getRegClass(TriCore::ERRegClassID), Reg);
    MCRegister Both = Pair ? Pair : DataPair;
    if (!Both || MRI.getSubReg(Both, TriCore::sub_odd) != Odd)
      return Error(S, "invalid register pair");
    if (DataPair)
      Reg = DataPair;
  }

  Operands.push_back(TriCoreOperand::createReg(Reg, Pair, S, E));
  if (!Half.empty())
    Operands.push_back(TriCoreOperand::createToken(
        StringSwitch<StringRef>(Half.lower())
            .Case("u", "u")
            .Case("l", "l")
            .Case("uu", "uu")
            .Case("ul", "ul")
            .Case("lu", "lu")
            .Case("ll", "ll"),
        S));
  return false;
}

// Parse $psw, the address of a core register in MFCR or MTCR.
//
// Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md,
// "Core registers"; TC-MC-002.
bool TriCoreAsmParser::parseCoreRegister(OperandVector &Operands) {
  SMLoc S = getLoc();
  StringRef Mnemonic =
      static_cast<TriCoreOperand &>(*Operands.front()).getToken();
  if (!Mnemonic.equals_insensitive("mfcr") &&
      !Mnemonic.equals_insensitive("mtcr"))
    return Error(S, "a core register is an operand of mfcr and mtcr only");
  Lex();
  // The lookup ignores the case.
  const TriCoreCoreRegister::CoreRegister *Register =
      getTok().is(AsmToken::Identifier)
          ? TriCoreCoreRegister::lookupCoreRegister(getTok().getString())
          : nullptr;
  if (!Register)
    return Error(S, "unknown core register");
  SMLoc E = getTok().getEndLoc();
  Lex();
  Operands.push_back(TriCoreOperand::createImm(
      MCConstantExpr::create(Register->Address, getContext()), S, E,
      /*IsOffset=*/false));
  return false;
}

bool TriCoreAsmParser::parseImmediate(OperandVector &Operands) {
  SMLoc S = getLoc(), E;
  unsigned Specifier = TriCore::S_None;
  if (getTok().is(AsmToken::Identifier) &&
      getLexer().peekTok().is(AsmToken::Colon)) {
    Specifier = StringSwitch<unsigned>(getTok().getString().lower())
                    .Case("hi", TriCore::S_HI)
                    .Case("lo", TriCore::S_LO)
                    .Case("sm", TriCore::S_SM)
                    .Default(TriCore::S_None);
    if (Specifier == TriCore::S_None)
      return Error(S, "unknown relocation specifier");
    Lex();
    Lex();
  }
  const MCExpr *Expr;
  if (getParser().parseExpression(Expr, E))
    return true;
  if (Specifier != TriCore::S_None)
    Expr = MCSpecifierExpr::create(Expr, Specifier, getContext(), S);
  bool IsOffset = Operands.size() > 1 &&
                  static_cast<TriCoreOperand &>(*Operands.back()).isToken() &&
                  static_cast<TriCoreOperand &>(*Operands.back()).getToken() ==
                      "]";
  Operands.push_back(TriCoreOperand::createImm(Expr, S, E, IsOffset));
  return false;
}

// [%a2]off  [%a2+]off  [+%a2]off  [%a2+c]off  [%a2+r]
bool TriCoreAsmParser::parseMemory(OperandVector &Operands) {
  auto AddToken = [&](StringRef Str) {
    Operands.push_back(TriCoreOperand::createToken(Str, getLoc()));
  };
  AddToken("[");
  Lex();
  if (getTok().is(AsmToken::Plus)) {
    AddToken("+");
    Lex();
  }
  SMLoc BaseLoc = getLoc();
  if (parseRegisterOperand(Operands))
    return true;
  MCRegister Base = Operands.back()->getReg();
  if (!getRegInfo().getRegClass(TriCore::ARRegClassID).contains(Base))
    return Error(BaseLoc, "expected an address register");
  if (getTok().is(AsmToken::Plus)) {
    SMLoc PlusLoc = getLoc();
    Lex();
    StringRef Mode = "+";
    if (getTok().is(AsmToken::Identifier)) {
      Mode = StringSwitch<StringRef>(getTok().getString().lower())
                 .Case("c", "+c")
                 .Case("r", "+r")
                 .Default("");
      if (Mode.empty())
        return TokError("expected 'c' or 'r'");
      Lex();
    }
    Operands.push_back(TriCoreOperand::createToken(Mode, PlusLoc));
  }
  if (getTok().isNot(AsmToken::RBrac))
    return TokError("expected ']'");
  AddToken("]");
  Lex();
  if (getTok().is(AsmToken::Comma) || getTok().is(AsmToken::EndOfStatement))
    return false;
  return parseImmediate(Operands);
}

bool TriCoreAsmParser::parseOperand(OperandVector &Operands) {
  switch (getTok().getKind()) {
  case AsmToken::LBrac:
    return parseMemory(Operands);
  case AsmToken::Percent:
    return parseRegisterOperand(Operands);
  case AsmToken::Dollar:
    return parseCoreRegister(Operands);
  default:
    return parseImmediate(Operands);
  }
}

bool TriCoreAsmParser::parseInstruction(ParseInstructionInfo &Info,
                                        StringRef Name, SMLoc NameLoc,
                                        OperandVector &Operands) {
  Operands.push_back(TriCoreOperand::createToken(Name, NameLoc));
  while (getTok().isNot(AsmToken::EndOfStatement)) {
    if (parseOperand(Operands))
      return true;
    if (getTok().is(AsmToken::EndOfStatement))
      break;
    if (parseToken(AsmToken::Comma, "expected ',' or the end of the statement"))
      return true;
  }
  return false;
}

// Instructions whose 16-bit form "op x, y" means "op x, x, y".
static bool hasTwoOperandForm(StringRef Mnemonic) {
  return StringSwitch<bool>(Mnemonic)
      .Cases({"add", "add.a", "adds", "and", "mul", "or", "sh", "sha", "sub",
              "subs", "xor"},
             true)
      .Default(false);
}

// Bytes that a load or store with a 16-bit post-increment form accesses, which
// is also its increment.
static unsigned getShortIncrement(StringRef Mnemonic) {
  return StringSwitch<unsigned>(Mnemonic)
      .Cases({"ld.bu", "st.b"}, 1)
      .Cases({"ld.h", "st.h"}, 2)
      .Cases({"ld.a", "ld.w", "st.a", "st.w"}, 4)
      .Default(0);
}

// Return the same instruction with an operand removed or added, where the
// syntax has an equivalent form for the other length. The result is empty if
// there is none.
static SmallVector<std::unique_ptr<MCParsedAsmOperand>, 8>
getEquivalent(const OperandVector &Operands, bool ForShort, MCContext &Ctx) {
  auto At = [&](unsigned I) -> TriCoreOperand & {
    return static_cast<TriCoreOperand &>(*Operands[I]);
  };
  // Index of the operand to remove, or the place where one is inserted.
  unsigned Index = 0;
  std::unique_ptr<TriCoreOperand> Insert;
  StringRef Mnemonic = At(0).getToken();

  if (hasTwoOperandForm(Mnemonic)) {
    if (ForShort && Operands.size() == 4 && At(1).isReg() && At(2).isReg() &&
        At(1).getReg() == At(2).getReg()) {
      Index = 2;
    } else if (!ForShort && Operands.size() == 3 && At(1).isReg() &&
               (At(2).isReg() || (Mnemonic != "and" && Mnemonic != "or"))) {
      Index = 2;
      Insert = At(1).clone();
    }
  } else {
    for (unsigned I = 1, E = Operands.size(); I != E && !Index; ++I) {
      if (!At(I).isToken() || At(I).getToken() != "]")
        continue;
      // "[%a2]0" is "[%a2]", and "[%a2+]4" is "[%a2+]" for a word.
      int64_t Implied = 0;
      if (At(I - 1).isToken()) {
        if (At(I - 1).getToken() != "+" || !getShortIncrement(Mnemonic))
          break;
        Implied = getShortIncrement(Mnemonic);
      } else if (At(I - 2).getToken() == "+") {
        break;
      }
      bool HasOffset = I + 1 != E && At(I + 1).isOffset();
      if (ForShort == HasOffset) {
        if (ForShort && !At(I + 1).isConstant(Implied))
          break;
        Index = I + 1;
        if (!ForShort)
          Insert = TriCoreOperand::createImm(
              MCConstantExpr::create(Implied, Ctx), At(I).getStartLoc(), At(I).getEndLoc(), true);
      }
    }
  }

  SmallVector<std::unique_ptr<MCParsedAsmOperand>, 8> Result;
  if (!Index)
    return Result;
  for (unsigned I = 0, E = Operands.size(); I <= E; ++I) {
    if (I == Index && Insert)
      Result.push_back(std::move(Insert));
    else if (I == Index && ForShort)
      continue;
    if (I != E)
      Result.push_back(At(I).clone());
  }
  return Result;
}

bool TriCoreAsmParser::matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                                               OperandVector &Operands,
                                               MCStreamer &Out,
                                               uint64_t &ErrorInfo,
                                               bool MatchingInlineAsm) {
  // Reference: TC-SEL-003.
  if (getSTI().getCPU().empty() && !ReportedMissingCPU) {
    ReportedMissingCPU = true;
    return Error(IDLoc, "no TriCore CPU selected; use -mcpu");
  }

  std::optional<Variant> Width = std::exchange(ForcedWidth, std::nullopt);
  MCInst Inst;
  FeatureBitset MissingFeatures;
  unsigned Result = Match_MnemonicFail;

  // Take the 16-bit form if there is one. Report the problem with the 32-bit
  // form, which accepts more, unless only the 16-bit form exists.
  auto Try = [&](const OperandVector &Ops, Variant V) {
    MCInst Candidate;
    uint64_t Info = ~0ULL;
    FeatureBitset Missing;
    unsigned R =
        MatchInstructionImpl(Ops, Candidate, Info, Missing, MatchingInlineAsm, V);
    if (R == Match_Success) {
      Inst = Candidate;
      return true;
    }
    if (&Ops == &Operands && R != Match_MnemonicFail) {
      Result = R;
      ErrorInfo = Info;
      MissingFeatures = Missing;
    }
    return false;
  };
  auto TryBoth = [&](Variant V) {
    if (Width && *Width != V)
      return false;
    if (Try(Operands, V))
      return true;
    auto Other = getEquivalent(Operands, V == Short, getContext());
    return !Other.empty() && Try(Other, V);
  };
  if (TryBoth(Short) || TryBoth(Wide)) {
    Inst.setLoc(IDLoc);
    Opcode = Inst.getOpcode();
    if (!MatchingInlineAsm)
      Out.emitInstruction(Inst, getSTI());
    return false;
  }

  SMLoc ErrorLoc = IDLoc;
  if (ErrorInfo != ~0ULL && ErrorInfo < Operands.size())
    ErrorLoc = Operands[ErrorInfo]->getStartLoc();
  switch (Result) {
  case Match_MnemonicFail:
    return Error(IDLoc, Width ? "no instruction with this name and length"
                              : "unrecognized instruction mnemonic");
  case Match_MissingFeature:
    return Error(IDLoc, "instruction requires the floating-point unit");
  case Match_InvalidOperand:
  case Match_InvalidTiedOperand:
    if (ErrorInfo != ~0ULL && ErrorInfo >= Operands.size())
      return Error(IDLoc, "too few operands for instruction");
    return Error(ErrorLoc, "invalid operand for instruction");
  default:
    if (ErrorInfo != ~0ULL && ErrorInfo >= Operands.size())
      return Error(IDLoc, "too few operands for instruction");
    if (const char *Diag =
            getMatchKindDiag(static_cast<TriCoreMatchResultTy>(Result)))
      return Error(ErrorLoc, Diag);
    return Error(ErrorLoc, "invalid operand for instruction");
  }
}

ParseStatus TriCoreAsmParser::parseDirective(AsmToken DirectiveID) {
  StringRef Name = DirectiveID.getString();
  if (Name.equals_insensitive(".code16"))
    ForcedWidth = Short;
  else if (Name.equals_insensitive(".code32"))
    ForcedWidth = Wide;
  else
    return ParseStatus::NoMatch;
  return parseEOL();
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeTriCoreAsmParser() {
  RegisterMCAsmParser<TriCoreAsmParser> X(getTheTriCoreTarget());
}
