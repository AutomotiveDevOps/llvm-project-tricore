//===-- TriCoreAsmBackend.cpp - TriCore assembler backend -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreFixupKinds.h"
#include "TriCoreMCTargetDesc.h"
#include "llvm/ADT/Enum.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

class TriCoreAsmBackend : public MCAsmBackend {
  uint8_t OSABI;

public:
  TriCoreAsmBackend(uint8_t OSABI)
      : MCAsmBackend(endianness::little), OSABI(OSABI) {
    // The names that .reloc accepts.
    constexpr EnumStringDef<uint16_t> RelocKindDefs[] = {
#define ELF_RELOC(X, Y) {{#X}, Y},
#include "llvm/BinaryFormat/ELFRelocs/TriCore.def"
#undef ELF_RELOC
        {{"BFD_RELOC_NONE"}, ELF::R_TRICORE_NONE},
        {{"BFD_RELOC_32"}, ELF::R_TRICORE_32ABS},
    };
    static constexpr auto RelocKinds = BUILD_ENUM_STRINGS(RelocKindDefs);
    TargetRelocKinds = RelocKinds;
  }

  std::unique_ptr<MCObjectTargetWriter>
  createObjectTargetWriter() const override {
    return createTriCoreELFObjectWriter(OSABI);
  }

  MCFixupKindInfo getFixupKindInfo(MCFixupKind Kind) const override;
  std::optional<bool> evaluateFixup(const MCFragment &F, MCFixup &Fixup,
                                    MCValue &Target, uint64_t &Value) override;
  void applyFixup(const MCFragment &F, const MCFixup &Fixup,
                  const MCValue &Target, uint8_t *Data, uint64_t Value,
                  bool IsResolved) override;

  bool mayNeedRelaxation(unsigned Opcode, ArrayRef<MCOperand> Operands,
                         const MCSubtargetInfo &STI) const override;
  bool fixupNeedsRelaxationAdvanced(const MCFragment &F, const MCFixup &Fixup,
                                    const MCValue &Target, uint64_t Value,
                                    bool Resolved) const override;
  void relaxInstruction(MCInst &MI, const MCSubtargetInfo &STI) const override;

  unsigned getMinimumNopSize() const override { return 2; }
  bool writeNopData(raw_ostream &OS, uint64_t Count,
                    const MCSubtargetInfo *STI) const override;
};

} // namespace

MCFixupKindInfo TriCoreAsmBackend::getFixupKindInfo(MCFixupKind Kind) const {
  // Most fields are split, so the offset and the size describe the whole
  // instruction. encodeFixup puts the bits in place.
  static const MCFixupKindInfo Infos[TriCore::NumTargetFixupKinds] = {
      {"fixup_tricore_rel24", 0, 32, 0},    {"fixup_tricore_abs24", 0, 32, 0},
      {"fixup_tricore_rel15", 0, 32, 0},    {"fixup_tricore_rel8", 0, 16, 0},
      {"fixup_tricore_rel4", 0, 16, 0},     {"fixup_tricore_rel5", 0, 16, 0},
      {"fixup_tricore_rel4far", 0, 16, 0},  {"fixup_tricore_rel4loop", 0, 16, 0},
      {"fixup_tricore_18abs", 0, 32, 0},    {"fixup_tricore_hi", 0, 32, 0},
      {"fixup_tricore_lo", 0, 32, 0},       {"fixup_tricore_lo2", 0, 32, 0},
      {"fixup_tricore_16sm", 0, 32, 0},     {"fixup_tricore_10sm", 0, 32, 0},
  };
  if (mc::isRelocation(Kind))
    return {};
  if (Kind < FirstTargetFixupKind)
    return MCAsmBackend::getFixupKindInfo(Kind);
  return Infos[Kind - FirstTargetFixupKind];
}

// Return why a branch cannot reach its target, or nullptr if it can.
static const char *checkBranch(unsigned Kind, int64_t Value) {
  int64_t Min, Max;
  switch (Kind) {
  case TriCore::fixup_tricore_rel24:
    Min = minIntN(25), Max = maxIntN(25);
    break;
  case TriCore::fixup_tricore_rel15:
    Min = minIntN(16), Max = maxIntN(16);
    break;
  case TriCore::fixup_tricore_rel8:
    Min = minIntN(9), Max = maxIntN(9);
    break;
  case TriCore::fixup_tricore_rel4:
    Min = 0, Max = 30;
    break;
  case TriCore::fixup_tricore_rel5:
    Min = 0, Max = 62;
    break;
  case TriCore::fixup_tricore_rel4far:
    Min = 32, Max = 62;
    break;
  case TriCore::fixup_tricore_rel4loop:
    Min = -32, Max = -2;
    break;
  default:
    return nullptr;
  }
  if (Value & 1)
    return "branch target is not aligned to 2 bytes";
  if (Value < Min || Value > Max)
    return "branch target out of range";
  return nullptr;
}

static uint32_t encodeBOL(uint32_t Value) {
  return (Value >> 6 & 0xf) << 28 | (Value >> 10 & 0x3f) << 22 |
         (Value & 0x3f) << 16;
}

// Return the bits of the instruction that hold Value.
// Reference: architecture manual volume 2 (V1.2.2), 1.2.1 and 1.2.2.
static uint32_t encodeFixup(unsigned Kind, uint64_t Value) {
  uint32_t V = Value;
  switch (Kind) {
  case TriCore::fixup_tricore_rel24:
    return (V >> 1 & 0xffff) << 16 | (V >> 17 & 0xff) << 8;
  case TriCore::fixup_tricore_abs24:
    return (V >> 1 & 0xffff) << 16 | (V >> 17 & 0xf) << 8 | (V >> 28) << 12;
  case TriCore::fixup_tricore_rel15:
    return (V >> 1 & 0x7fff) << 16;
  case TriCore::fixup_tricore_rel8:
    return (V >> 1 & 0xff) << 8;
  // Bias 32 and -32 change only bits above the 4-bit field.
  case TriCore::fixup_tricore_rel4:
  case TriCore::fixup_tricore_rel4far:
  case TriCore::fixup_tricore_rel4loop:
    return (V >> 1 & 0xf) << 8;
  case TriCore::fixup_tricore_rel5:
    return (V >> 1 & 0xf) << 8 | (V >> 5 & 1) << 7;
  case TriCore::fixup_tricore_18abs:
    return (V >> 6 & 0xf) << 28 | (V >> 10 & 0xf) << 22 | (V & 0x3f) << 16 |
           (V >> 28) << 12;
  case TriCore::fixup_tricore_hi:
    // The low half is added as a signed number.
    return ((V + 0x8000) >> 16) << 12;
  case TriCore::fixup_tricore_lo:
    return (V & 0xffff) << 12;
  case TriCore::fixup_tricore_lo2:
  case TriCore::fixup_tricore_16sm:
    return encodeBOL(V);
  case TriCore::fixup_tricore_10sm:
    return encodeBOL(V & 0x3ff);
  }
  llvm_unreachable("unknown fixup");
}

std::optional<bool> TriCoreAsmBackend::evaluateFixup(const MCFragment &,
                                                     MCFixup &Fixup, MCValue &,
                                                     uint64_t &) {
  // Only the linker knows the small data base address.
  if (Fixup.getKind() == TriCore::fixup_tricore_16sm ||
      Fixup.getKind() == TriCore::fixup_tricore_10sm)
    return false;
  return std::nullopt;
}

void TriCoreAsmBackend::applyFixup(const MCFragment &F, const MCFixup &Fixup,
                                   const MCValue &Target, uint8_t *Data,
                                   uint64_t Value, bool IsResolved) {
  maybeAddReloc(F, Fixup, Target, Value, IsResolved);
  // The relocation record holds the addend.
  if (!IsResolved || mc::isRelocation(Fixup.getKind()))
    return;

  unsigned Kind = Fixup.getKind();
  uint64_t Bits = Value;
  if (Kind >= FirstTargetFixupKind) {
    if (const char *Error = checkBranch(Kind, static_cast<int64_t>(Value))) {
      getContext().reportError(Fixup.getLoc(), Error);
      return;
    }
    uint32_t Address = Value;
    if (Kind == TriCore::fixup_tricore_18abs && (Address & 0x0fffc000)) {
      getContext().reportError(Fixup.getLoc(),
                               "address is not in the first 16 KiB of a "
                               "segment");
      return;
    }
    if (Kind == TriCore::fixup_tricore_abs24 && (Address & 0x0fe00001)) {
      getContext().reportError(Fixup.getLoc(),
                               "address is odd or not in the first 2 MiB of a "
                               "segment");
      return;
    }
    Bits = encodeFixup(Kind, Value);
  }
  unsigned Size = getFixupKindInfo(Fixup.getKind()).TargetSize / 8;
  for (unsigned I = 0; I != Size; ++I)
    Data[I] |= static_cast<uint8_t>(Bits >> (I * 8));
}

// Return the next longer form of a 16-bit branch, or 0 if there is none.
static unsigned getRelaxedOpcode(unsigned Opcode) {
  switch (Opcode) {
  case TriCore::J_SB:
    return TriCore::J_B;
  case TriCore::CALL_SB:
    return TriCore::CALL_B;
  case TriCore::JEQ_SBC_D15ii:
  case TriCore::JZ_SB:
  case TriCore::JZ_SBR:
    return TriCore::JEQ_BRC;
  case TriCore::JNE_SBC_D15ii:
  case TriCore::JNZ_SB:
  case TriCore::JNZ_SBR:
    return TriCore::JNE_BRC;
  case TriCore::JEQ_SBR_D15Di:
    return TriCore::JEQ_BRR;
  case TriCore::JNE_SBR_D15Di:
    return TriCore::JNE_BRR;
  case TriCore::JGEZ_SBR:
  case TriCore::JGTZ_SBR:
    return TriCore::JGE_BRC;
  case TriCore::JLEZ_SBR:
  case TriCore::JLTZ_SBR:
    return TriCore::JLT_BRC;
  case TriCore::JZ_A_SBR:
    return TriCore::JZ_A_BRR;
  case TriCore::JNZ_A_SBR:
    return TriCore::JNZ_A_BRR;
  case TriCore::JZ_T_SBRN:
    return TriCore::JZ_T_BRN;
  case TriCore::JNZ_T_SBRN:
    return TriCore::JNZ_T_BRN;
  case TriCore::LOOP_SBR:
    return TriCore::LOOP_BRR;
  default:
    return 0;
  }
}

bool TriCoreAsmBackend::mayNeedRelaxation(unsigned Opcode,
                                          ArrayRef<MCOperand> Operands,
                                          const MCSubtargetInfo &STI) const {
  return getRelaxedOpcode(Opcode) && Operands.back().isExpr();
}

bool TriCoreAsmBackend::fixupNeedsRelaxationAdvanced(const MCFragment &,
                                                     const MCFixup &Fixup,
                                                     const MCValue &,
                                                     uint64_t Value,
                                                     bool Resolved) const {
  return !Resolved ||
         checkBranch(Fixup.getKind(), static_cast<int64_t>(Value));
}

void TriCoreAsmBackend::relaxInstruction(MCInst &MI,
                                         const MCSubtargetInfo &STI) const {
  const MCInst Old = MI;
  unsigned Opcode = Old.getOpcode();
  MI.setOpcode(getRelaxedOpcode(Opcode));
  MI.clear();
  auto Rebuild = [&](std::initializer_list<MCOperand> Operands) {
    for (const MCOperand &Op : Operands)
      MI.addOperand(Op);
  };
  const MCOperand D15 = MCOperand::createReg(TriCore::D15);
  const MCOperand &Target = Old.getOperand(Old.getNumOperands() - 1);

  switch (Opcode) {
  // The implicit D15 becomes an operand.
  case TriCore::JEQ_SBC_D15ii:
  case TriCore::JNE_SBC_D15ii:
  case TriCore::JEQ_SBR_D15Di:
  case TriCore::JNE_SBR_D15Di:
  case TriCore::JZ_T_SBRN:
  case TriCore::JNZ_T_SBRN:
    Rebuild({D15, Old.getOperand(0), Target});
    return;
  // Comparisons with zero become comparisons with a constant.
  case TriCore::JZ_SB:
  case TriCore::JNZ_SB:
    Rebuild({D15, MCOperand::createImm(0), Target});
    return;
  case TriCore::JZ_SBR:
  case TriCore::JNZ_SBR:
  case TriCore::JGEZ_SBR:
  case TriCore::JLTZ_SBR:
    Rebuild({Old.getOperand(0), MCOperand::createImm(0), Target});
    return;
  // x > 0 is x >= 1, and x <= 0 is x < 1.
  case TriCore::JGTZ_SBR:
  case TriCore::JLEZ_SBR:
    Rebuild({Old.getOperand(0), MCOperand::createImm(1), Target});
    return;
  default:
    for (const MCOperand &Op : Old)
      MI.addOperand(Op);
    return;
  }
}

bool TriCoreAsmBackend::writeNopData(raw_ostream &OS, uint64_t Count,
                                     const MCSubtargetInfo *STI) const {
  if (Count % 2)
    return false;
  // The 16-bit NOP is 0x0000.
  OS.write_zeros(Count);
  return true;
}

MCAsmBackend *llvm::createTriCoreAsmBackend(const Target &T,
                                            const MCSubtargetInfo &STI,
                                            const MCRegisterInfo &MRI,
                                            const MCTargetOptions &Options) {
  return new TriCoreAsmBackend(
      MCELFObjectTargetWriter::getOSABI(STI.getTargetTriple().getOS()));
}
