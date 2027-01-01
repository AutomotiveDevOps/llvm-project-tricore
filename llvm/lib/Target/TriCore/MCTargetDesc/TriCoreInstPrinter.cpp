//===-- TriCoreInstPrinter.cpp - TriCore assembly printer -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreInstPrinter.h"
#include "TriCoreMCTargetDesc.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

#include "TriCoreGenAsmWriter.inc"

bool TriCoreInstPrinter::applyTargetSpecificCLOption(StringRef Opt) {
  if (Opt != "explicit-width")
    return false;
  ExplicitWidth = true;
  return true;
}

void TriCoreInstPrinter::printInst(const MCInst *MI, uint64_t Address,
                                   StringRef Annot, const MCSubtargetInfo &STI,
                                   raw_ostream &O) {
  if (ExplicitWidth)
    O << (MII.get(MI->getOpcode()).getSize() == 2 ? "\t.code16;" : "\t.code32;");
  printInstruction(MI, Address, O);
  printAnnotation(O, Annot);
}

void TriCoreInstPrinter::printRegName(raw_ostream &O, MCRegister Reg) {
  O << '%' << getRegisterName(Reg);
}

void TriCoreInstPrinter::printOperand(const MCInst *MI, unsigned OpNo,
                                      raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isReg())
    printRegName(O, Op.getReg());
  else
    printImm(MI, OpNo, O);
}

void TriCoreInstPrinter::printAddrPair(const MCInst *MI, unsigned OpNo,
                                       raw_ostream &O) {
  MCRegister Pair = MI->getOperand(OpNo).getReg();
  printRegName(O, MRI.getSubReg(Pair, TriCore::sub_even));
}

void TriCoreInstPrinter::printImm(const MCInst *MI, unsigned OpNo,
                                  raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isImm())
    O << formatImm(Op.getImm());
  else
    MAI.printExpr(O, *Op.getExpr());
}

void TriCoreInstPrinter::printAddress(const MCInst *MI, unsigned OpNo,
                                      raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isImm())
    O << formatHex(static_cast<uint64_t>(static_cast<uint32_t>(Op.getImm())));
  else
    MAI.printExpr(O, *Op.getExpr());
}

// A bare number is an absolute address in the assembler, so a distance is
// written relative to the location counter.
void TriCoreInstPrinter::printBranchTarget(const MCInst *MI, uint64_t Address,
                                           unsigned OpNo, raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (!Op.isImm()) {
    MAI.printExpr(O, *Op.getExpr());
    return;
  }
  if (PrintBranchImmAsAddress) {
    uint32_t Target = Address + Op.getImm();
    markup(O, Markup::Target) << formatHex(static_cast<uint64_t>(Target));
    return;
  }
  O << '.' << (Op.getImm() < 0 ? "" : "+") << Op.getImm();
}
