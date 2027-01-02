//===-- TriCore.h - TriCore code generator passes ---------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TRICORE_TRICORE_H
#define LLVM_LIB_TARGET_TRICORE_TRICORE_H

#include "llvm/Support/CodeGen.h"

namespace llvm {

class AsmPrinter;
class FunctionPass;
class MachineInstr;
class MCInst;
class PassRegistry;
class TriCoreTargetMachine;

FunctionPass *createTriCoreISelDag(TriCoreTargetMachine &TM,
                                   CodeGenOptLevel OptLevel);

/// Move pointers from data registers to address registers.
FunctionPass *createTriCoreAddressRegistersPass();
FunctionPass *createTriCoreLoopCountersPass();

/// Translate \p MI to the instruction that is emitted for it.
void lowerTriCoreInstruction(const MachineInstr &MI, MCInst &Out,
                             AsmPrinter &AP);

void initializeTriCoreAddressRegistersPass(PassRegistry &);
void initializeTriCoreAsmPrinterPass(PassRegistry &);
void initializeTriCoreDAGToDAGISelLegacyPass(PassRegistry &);
void initializeTriCoreLoopCountersPass(PassRegistry &);

namespace TriCoreII {
/// Target flags of a symbol operand.
enum TOF { MO_None, MO_HI, MO_LO };
} // namespace TriCoreII

} // namespace llvm

#endif // LLVM_LIB_TARGET_TRICORE_TRICORE_H
