//===- TriCore.cpp --------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Infineon TriCore is a 32-bit microcontroller architecture. Programs are
// linked statically for bare metal, and the memory map comes from a linker
// script.
//
// Reference: TriCore EABI v2.9, 4.1.3 (e_flags), 4.3 (base symbols), 4.4
// (relocations) and 2.5.2 (calls that are out of range).
// Reference: plans/20270101_020043_tricore-llvm-backend.md, TODO "LLD:
// relocations, range checks, flag merge".
//
//===----------------------------------------------------------------------===//

#include "InputFiles.h"
#include "OutputSections.h"
#include "RelocScan.h"
#include "SymbolTable.h"
#include "Symbols.h"
#include "SyntheticSections.h"
#include "Target.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::object;
using namespace llvm::support::endian;
using namespace llvm::ELF;
using namespace lld;
using namespace lld::elf;

// R_TRICORE_24REL on an instruction that must not go through a thunk. This is
// an internal number that is not part of the EABI.
#define INTERNAL_R_TRICORE_24REL_NOTHUNK 256

namespace {
class TriCore final : public TargetInfo {
public:
  TriCore(Ctx &);
  uint32_t calcEFlags() const override;
  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void scanSectionImpl(InputSection &sec, ArrayRef<Elf_Rela> rels,
                       unsigned shard) override;
  bool needsThunk(RelExpr expr, RelType type, const InputFile *file,
                  uint64_t branchAddr, const Symbol &s,
                  int64_t a) const override;
  uint32_t getThunkSectionSpacing() const override;
  bool inBranchRange(RelType type, uint64_t src, uint64_t dst) const override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
  void relocateAlloc(InputSection &sec, uint8_t *buf) const override;
};
} // namespace

TriCore::TriCore(Ctx &ctx) : TargetInfo(ctx) {
  // "j" to itself, twice. DEBUG does nothing when no debugger is attached.
  trapInstr = {0x3c, 0x00, 0x3c, 0x00};
  defaultImageBase = 0;
  needsThunks = true;
}

// Each core runs the code of the cores before it, so the output needs the
// newest core of the inputs.
uint32_t TriCore::calcEFlags() const {
  for (SharedFile *f : ctx.sharedFiles)
    Err(ctx) << f << ": dynamic linking is not supported on TriCore";

  static constexpr uint32_t cores[] = {EF_TRICORE_V1_2,   EF_TRICORE_V1_3,
                                       EF_TRICORE_V1_3_1, EF_TRICORE_V1_6,
                                       EF_TRICORE_V1_6_1, EF_TRICORE_V1_6_2};
  size_t newest = 0;
  bool seen = false;
  for (ELFFileBase *f : ctx.objectFiles) {
    // Tools that wrap plain data in an object file name no core.
    auto hasCode = [&](const InputSection *s) {
      return s && s != ctx.discardedSec && (s->flags & SHF_EXECINSTR) &&
             s->getSize() != 0;
    };
    if (f->eflags == 0 && llvm::none_of(f->getSections(), hasCode))
      continue;
    const uint32_t *it = llvm::find(cores, f->eflags);
    if (it == std::end(cores)) {
      Err(ctx) << f << ": unsupported TriCore architecture in e_flags: 0x"
               << utohexstr(f->eflags);
      continue;
    }
    newest = std::max<size_t>(newest, it - cores);
    seen = true;
  }
  return seen ? cores[newest] : 0;
}

// Only needed to support relocations used by relocateNonAlloc and .eh_frame.
RelExpr TriCore::getRelExpr(RelType type, const Symbol &s,
                            const uint8_t *loc) const {
  switch (type) {
  case R_TRICORE_NONE:
    return R_NONE;
  case R_TRICORE_32ABS:
    return R_ABS;
  case R_TRICORE_32REL:
    return R_PC;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

// J, JL, CALL and FCALL. Setting bit 7 gives JA, JLA, CALLA and FCALLA.
static bool hasAbsoluteForm(uint8_t opcode) {
  return opcode == 0x1d || opcode == 0x5d || opcode == 0x6d || opcode == 0x61;
}

void TriCore::scanSectionImpl(InputSection &sec, ArrayRef<Elf_Rela> rels,
                              unsigned shard) {
  RelocScan rs(ctx, &sec, shard);
  sec.relocations.reserve(rels.size());
  ArrayRef<uint8_t> content = sec.content();
  for (const Elf_Rela &rel : rels) {
    uint32_t symIdx = rel.getSymbol(false);
    Symbol &sym = sec.file->getSymbol(symIdx);
    uint64_t offset = rel.r_offset;
    RelType type = rel.getType(false);
    if (type == R_TRICORE_NONE)
      continue;
    // Every other supported relocation patches four bytes.
    if (offset + 4 > content.size()) {
      Err(ctx) << &sec << ": relocation " << type << " at offset 0x"
               << utohexstr(offset) << " is outside the section";
      continue;
    }
    if (sym.isUndefined() && symIdx != 0 &&
        rs.maybeReportUndefined(cast<Undefined>(sym), offset))
      continue;
    const uint8_t *loc = content.data() + offset;
    int64_t addend = rel.r_addend;
    if (sym.isTls() || sym.isGnuIFunc()) {
      Err(ctx) << getErrorLoc(ctx, loc) << "relocation " << type << " against "
               << (sym.isTls() ? "thread-local" : "ifunc") << " symbol " << &sym
               << " is not supported";
      continue;
    }

    switch (type) {
    case R_TRICORE_24REL:
      // The thunk changes A12. FCALL does not save it, and the EABI allows
      // this only for CALL, J and JL.
      if (!hasAbsoluteForm(*loc) || *loc == 0x61)
        type = INTERNAL_R_TRICORE_24REL_NOTHUNK;
      [[fallthrough]];
    case R_TRICORE_32REL:
    case R_TRICORE_15REL:
      rs.processR_PC(type, offset, addend, sym);
      continue;

    case R_TRICORE_32ABS:
    case R_TRICORE_24ABS:
    case R_TRICORE_18ABS:
    case R_TRICORE_HI:
    case R_TRICORE_LO:
    case R_TRICORE_LO2:
    // relocateAlloc subtracts the base register.
    case R_TRICORE_16SM:
    case R_TRICORE_10SM:
    case R_TRICORE_16LI:
    case R_TRICORE_10LI:
    case R_TRICORE_16A8:
    case R_TRICORE_10A8:
    case R_TRICORE_16A9:
    case R_TRICORE_10A9:
      rs.process(R_ABS, type, offset, sym, addend);
      continue;

    case R_TRICORE_PCPHI:
    case R_TRICORE_PCPLO:
    case R_TRICORE_PCPPAGE:
    case R_TRICORE_PCPOFF:
    case R_TRICORE_PCPTEXT:
      Err(ctx) << getErrorLoc(ctx, loc) << "relocation " << type
               << " is for the PCP, which is not supported";
      continue;

    default:
      Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
               << ") against symbol " << &sym;
      continue;
    }
  }
}

// An absolute branch reaches the first 2 MiB of each 256 MiB segment.
static bool isAbs24(uint32_t addr) { return (addr & 0x0fe00001) == 0; }

bool TriCore::inBranchRange(RelType type, uint64_t src, uint64_t dst) const {
  return isInt<25>(SignExtend64<32>(dst - src)) || isAbs24(dst);
}

bool TriCore::needsThunk(RelExpr expr, RelType type, const InputFile *file,
                         uint64_t branchAddr, const Symbol &s,
                         int64_t a) const {
  if (type != R_TRICORE_24REL)
    return false;
  uint64_t dst = s.getVA(ctx, a);
  // relocate reports an odd address.
  return !(dst & 1) && !inBranchRange(type, branchAddr, dst);
}

uint32_t TriCore::getThunkSectionSpacing() const {
  // Branches reach 16 MiB. This leaves room for the thunks.
  return 0x1000000 - 0x30000;
}

static void writeField(uint8_t *loc, uint32_t mask, uint32_t bits) {
  write32le(loc, (read32le(loc) & ~mask) | bits);
}

static void writeBO(uint8_t *loc, uint32_t v) {
  writeField(loc, 0xf03f0000, (v >> 6 & 0xf) << 28 | (v & 0x3f) << 16);
}

static void writeBOL(uint8_t *loc, uint32_t v) {
  writeField(loc, 0xffff0000,
             (v >> 6 & 0xf) << 28 | (v >> 10 & 0x3f) << 22 | (v & 0x3f) << 16);
}

static void writeRLC(uint8_t *loc, uint32_t v) {
  writeField(loc, 0x0ffff000, (v & 0xffff) << 12);
}

static void writeAbs24(uint8_t *loc, uint32_t v) {
  writeField(loc, 0xffffff00,
             (v >> 1 & 0xffff) << 16 | (v >> 28) << 12 | (v >> 17 & 0xf) << 8);
}

static void reportAddress(Ctx &ctx, uint8_t *loc, const Relocation &rel,
                          uint32_t addr, const char *region) {
  auto diag = Err(ctx);
  diag << getErrorLoc(ctx, loc) << "relocation " << rel.type << ": address 0x"
       << utohexstr(addr) << " is not in the first " << region
       << " of a 256 MiB segment";
  if (rel.sym && !rel.sym->getName().empty())
    diag << "; references '" << rel.sym << '\'';
}

void TriCore::relocate(uint8_t *loc, const Relocation &rel,
                       uint64_t val) const {
  switch (rel.type) {
  case R_TRICORE_NONE:
    break;
  case R_TRICORE_32REL:
  case R_TRICORE_32ABS:
    write32le(loc, val);
    break;
  case R_TRICORE_24REL:
    checkInt(ctx, loc, val, 25, rel);
    checkAlignment(ctx, loc, val, 2, rel);
    writeField(loc, 0xffffff00,
               (val >> 1 & 0xffff) << 16 | (val >> 17 & 0xff) << 8);
    break;
  case R_TRICORE_15REL:
    checkInt(ctx, loc, val, 16, rel);
    checkAlignment(ctx, loc, val, 2, rel);
    writeField(loc, 0x7fff0000, (val >> 1 & 0x7fff) << 16);
    break;
  case R_TRICORE_24ABS:
    checkAlignment(ctx, loc, val, 2, rel);
    if (!isAbs24(val & ~uint64_t(1)))
      reportAddress(ctx, loc, rel, val, "2 MiB");
    writeAbs24(loc, val);
    break;
  case R_TRICORE_18ABS: {
    uint32_t v = val;
    if (v & 0x0fffc000)
      reportAddress(ctx, loc, rel, v, "16 KiB");
    writeField(loc, 0xf3fff000,
               (v >> 6 & 0xf) << 28 | (v >> 10 & 0xf) << 22 |
                   (v & 0x3f) << 16 | (v >> 28) << 12);
    break;
  }
  case R_TRICORE_HI:
    // The low half is added as a signed number.
    writeRLC(loc, (val + 0x8000) >> 16);
    break;
  case R_TRICORE_LO:
    writeRLC(loc, val);
    break;
  case R_TRICORE_LO2:
    writeBOL(loc, val);
    break;
  case R_TRICORE_16SM:
  case R_TRICORE_16LI:
  case R_TRICORE_16A8:
  case R_TRICORE_16A9:
    checkInt(ctx, loc, val, 16, rel);
    writeBOL(loc, val);
    break;
  case R_TRICORE_10SM:
  case R_TRICORE_10LI:
  case R_TRICORE_10A8:
  case R_TRICORE_10A9:
    checkInt(ctx, loc, val, 10, rel);
    writeBO(loc, val);
    break;
  default:
    llvm_unreachable("unknown relocation");
  }
}

// Return the number of the address register that the relocation is relative to,
// or -1. The small data relocations follow the register in the instruction.
static int getBaseReg(RelType type, const uint8_t *loc) {
  switch (type) {
  case R_TRICORE_16SM:
  case R_TRICORE_10SM:
    return loc[1] >> 4;
  case R_TRICORE_16LI:
  case R_TRICORE_10LI:
    return 1;
  case R_TRICORE_16A8:
  case R_TRICORE_10A8:
    return 8;
  case R_TRICORE_16A9:
  case R_TRICORE_10A9:
    return 9;
  default:
    return -1;
  }
}

// Find the symbol that startup code loads into the base register. The EABI
// names those for A0 and A1. The other names are the ones that GNU ld uses.
static Defined *getBaseSymbol(Ctx &ctx, int reg) {
  auto find = [&](StringRef name) {
    return dyn_cast_or_null<Defined>(ctx.symtab->find(name));
  };
  switch (reg) {
  case 0:
    return find("_SMALL_DATA_");
  case 1:
    if (Defined *d = find("_LITERAL_DATA_"))
      return d;
    return find("_SMALL_DATA2_");
  case 8:
    return find("_SMALL_DATA3_");
  case 9:
    return find("_SMALL_DATA4_");
  default:
    return nullptr;
  }
}

void TriCore::relocateAlloc(InputSection &sec, uint8_t *buf) const {
  uint64_t secAddr = sec.getOutputSection()->addr + sec.outSecOff;
  for (Relocation rel : sec.relocs()) {
    uint8_t *loc = buf + rel.offset;
    uint64_t p = secAddr + rel.offset;
    uint64_t val = SignExtend64<32>(sec.getRelocTargetVA(ctx, rel, p));

    if (rel.type == INTERNAL_R_TRICORE_24REL_NOTHUNK)
      rel.type = R_TRICORE_24REL;
    if (rel.type == R_TRICORE_24REL && !isInt<25>(val) &&
        hasAbsoluteForm(*loc) && isAbs24(p + val)) {
      *loc |= 0x80;
      writeAbs24(loc, p + val);
      continue;
    }

    if (int reg = getBaseReg(rel.type, loc); reg >= 0) {
      // GNU as gives the numbers of the A1, A8 and A9 relocations to other
      // fields, so the instruction has to agree.
      if (reg != loc[1] >> 4) {
        Err(ctx) << getErrorLoc(ctx, loc) << "relocation " << rel.type
                 << " needs an instruction with base register %a" << reg;
        continue;
      }
      Defined *base = getBaseSymbol(ctx, reg);
      if (!base) {
        Err(ctx) << getErrorLoc(ctx, loc) << "relocation " << rel.type
                 << " needs a symbol for the value of base register %a" << reg;
        continue;
      }
      val = SignExtend64<32>(val - base->getVA(ctx));
    }
    relocate(loc, rel, val);
  }
}

void elf::setTriCoreTargetInfo(Ctx &ctx) { ctx.target.reset(new TriCore(ctx)); }
