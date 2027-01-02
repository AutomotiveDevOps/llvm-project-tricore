//===-- TriCoreELFObjectWriter.cpp - TriCore ELF writer -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreFixupKinds.h"
#include "TriCoreMCTargetDesc.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCSectionELF.h"
#include "llvm/MC/MCValue.h"

using namespace llvm;

namespace {

class TriCoreELFObjectWriter : public MCELFObjectTargetWriter {
public:
  TriCoreELFObjectWriter(uint8_t OSABI)
      : MCELFObjectTargetWriter(/*Is64Bit=*/false, OSABI, ELF::EM_TRICORE,
                                /*HasRelocationAddend=*/true) {}

protected:
  unsigned getRelocType(const MCFixup &Fixup, const MCValue &Target,
                        bool IsPCRel) const override;
  bool needsRelocateWithSymbol(const MCValue &Target,
                               unsigned Type) const override;
};

} // namespace

// Reference: TriCore EABI v2.9, relocation type table.
unsigned TriCoreELFObjectWriter::getRelocType(const MCFixup &Fixup,
                                              const MCValue &Target,
                                              bool IsPCRel) const {
  switch (Fixup.getKind()) {
  case FK_Data_4:
    return IsPCRel ? ELF::R_TRICORE_32REL : ELF::R_TRICORE_32ABS;
  case TriCore::fixup_tricore_rel24:
    return ELF::R_TRICORE_24REL;
  case TriCore::fixup_tricore_abs24:
    return ELF::R_TRICORE_24ABS;
  case TriCore::fixup_tricore_rel15:
    return ELF::R_TRICORE_15REL;
  case TriCore::fixup_tricore_18abs:
    return ELF::R_TRICORE_18ABS;
  case TriCore::fixup_tricore_hi:
    return ELF::R_TRICORE_HI;
  case TriCore::fixup_tricore_lo:
    return ELF::R_TRICORE_LO;
  case TriCore::fixup_tricore_lo2:
    return ELF::R_TRICORE_LO2;
  case TriCore::fixup_tricore_16sm:
    return ELF::R_TRICORE_16SM;
  case TriCore::fixup_tricore_10sm:
    return ELF::R_TRICORE_10SM;
  }
  reportError(Fixup.getLoc(), "the EABI has no relocation for this operand");
  return ELF::R_TRICORE_NONE;
}

// GNU ld merges the strings of a section, but it does not correct the addend of
// these relocations when they use the symbol of the section.
// This also applies to the strings of the debug information.
//
// Reference: plans/20270101_214109_tricore-firmware-fixes.md, "Fixes";
// TC-ELF-004.
bool TriCoreELFObjectWriter::needsRelocateWithSymbol(const MCValue &Target,
                                                     unsigned Type) const {
  const MCSymbol *Symbol = Target.getAddSym();
  if (!Symbol || !Symbol->isInSection())
    return false;
  return static_cast<const MCSectionELF &>(Symbol->getSection()).getFlags() &
         ELF::SHF_MERGE;
}

std::unique_ptr<MCObjectTargetWriter>
llvm::createTriCoreELFObjectWriter(unsigned char OSABI) {
  return std::make_unique<TriCoreELFObjectWriter>(OSABI);
}
