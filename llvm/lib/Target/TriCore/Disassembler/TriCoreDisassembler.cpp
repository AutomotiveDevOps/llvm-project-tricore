//===-- TriCoreDisassembler.cpp - TriCore disassembler --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/TriCoreMCTargetDesc.h"
#include "TargetInfo/TriCoreTargetInfo.h"
#include "llvm/MC/MCDecoder.h"
#include "llvm/MC/MCDecoderOps.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;
using namespace llvm::MCD;

#define DEBUG_TYPE "tricore-disassembler"

using DecodeStatus = MCDisassembler::DecodeStatus;

namespace {

class TriCoreDisassembler : public MCDisassembler {
public:
  TriCoreDisassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}

  DecodeStatus getInstruction(MCInst &MI, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t Address,
                              raw_ostream &CStream) const override;
};

} // namespace

// The register enumerations are in the order of the encodings.
static_assert(TriCore::D15 == TriCore::D0 + 15);
static_assert(TriCore::A15 == TriCore::A0 + 15);
static_assert(TriCore::E14 == TriCore::E0 + 7);
static_assert(TriCore::P14 == TriCore::P0 + 7);

static DecodeStatus DecodeDRRegisterClass(MCInst &MI, uint64_t RegNo, uint64_t,
                                          const MCDisassembler *) {
  MI.addOperand(MCOperand::createReg(TriCore::D0 + RegNo));
  return MCDisassembler::Success;
}

static DecodeStatus DecodeARRegisterClass(MCInst &MI, uint64_t RegNo, uint64_t,
                                          const MCDisassembler *) {
  MI.addOperand(MCOperand::createReg(TriCore::A0 + RegNo));
  return MCDisassembler::Success;
}

// A pair is named by its even register. An odd number is reserved.
static DecodeStatus DecodeERRegisterClass(MCInst &MI, uint64_t RegNo, uint64_t,
                                          const MCDisassembler *) {
  if (RegNo % 2)
    return MCDisassembler::Fail;
  MI.addOperand(MCOperand::createReg(TriCore::E0 + RegNo / 2));
  return MCDisassembler::Success;
}

static DecodeStatus DecodePRRegisterClass(MCInst &MI, uint64_t RegNo, uint64_t,
                                          const MCDisassembler *) {
  if (RegNo % 2)
    return MCDisassembler::Fail;
  MI.addOperand(MCOperand::createReg(TriCore::P0 + RegNo / 2));
  return MCDisassembler::Success;
}

template <bool Signed, unsigned Width, int Scale, int Bias>
static DecodeStatus decodeImm(MCInst &MI, uint64_t Field, uint64_t,
                              const MCDisassembler *) {
  int64_t Value = Signed ? SignExtend64<Width>(Field) : Field;
  MI.addOperand(MCOperand::createImm(Value * Scale + Bias));
  return MCDisassembler::Success;
}

static DecodeStatus decodeMulShift(MCInst &MI, uint64_t Field, uint64_t,
                                   const MCDisassembler *) {
  if (Field > 1)
    return MCDisassembler::Fail;
  MI.addOperand(MCOperand::createImm(Field));
  return MCDisassembler::Success;
}

static DecodeStatus decodeAbs18(MCInst &MI, uint64_t Field, uint64_t,
                                const MCDisassembler *) {
  MI.addOperand(MCOperand::createImm((Field >> 14) << 28 | (Field & 0x3fff)));
  return MCDisassembler::Success;
}

static DecodeStatus decodeAbs18High(MCInst &MI, uint64_t Field, uint64_t,
                                    const MCDisassembler *) {
  MI.addOperand(MCOperand::createImm(Field << 14));
  return MCDisassembler::Success;
}

static DecodeStatus decodeAbs24(MCInst &MI, uint64_t Field, uint64_t,
                                const MCDisassembler *) {
  MI.addOperand(
      MCOperand::createImm((Field >> 20) << 28 | (Field & 0xfffff) << 1));
  return MCDisassembler::Success;
}

#include "TriCoreGenDisassemblerTables.inc"

DecodeStatus TriCoreDisassembler::getInstruction(MCInst &MI, uint64_t &Size,
                                                 ArrayRef<uint8_t> Bytes,
                                                 uint64_t Address,
                                                 raw_ostream &CStream) const {
  // Bit 0 gives the length, also for a word that is not an instruction. The
  // next instruction is then still found.
  Size = Bytes.size();
  if (Bytes.size() < 2)
    return MCDisassembler::Fail;
  if (!(Bytes[0] & 1)) {
    Size = 2;
    return decodeInstruction(DecoderTableTriCore16, MI,
                             support::endian::read16le(Bytes.data()), Address,
                             this, STI);
  }
  if (Bytes.size() < 4)
    return MCDisassembler::Fail;
  Size = 4;
  return decodeInstruction(DecoderTableTriCore32, MI,
                           support::endian::read32le(Bytes.data()), Address,
                           this, STI);
}

static MCDisassembler *createTriCoreDisassembler(const Target &T,
                                                 const MCSubtargetInfo &STI,
                                                 MCContext &Ctx) {
  return new TriCoreDisassembler(STI, Ctx);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeTriCoreDisassembler() {
  TargetRegistry::RegisterMCDisassembler(getTheTriCoreTarget(),
                                         createTriCoreDisassembler);
}
