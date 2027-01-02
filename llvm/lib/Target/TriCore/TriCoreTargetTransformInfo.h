//===-- TriCoreTargetTransformInfo.h - Costs for the optimizer --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// What the optimizer has to know about TriCore to choose between forms of a
// loop.
//
// Plans: 15@plans/20270101_223954_array-loops-post-increment.md
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TRICORE_TRICORETARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_TRICORE_TRICORETARGETTRANSFORMINFO_H

#include "TriCoreSubtarget.h"
#include "TriCoreTargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

namespace llvm {

class TriCoreTTIImpl final : public BasicTTIImplBase<TriCoreTTIImpl> {
  using BaseT = BasicTTIImplBase<TriCoreTTIImpl>;
  using TTI = TargetTransformInfo;
  friend BaseT;

  const TriCoreSubtarget *ST;
  const TriCoreTargetLowering *TLI;

  const TriCoreSubtarget *getST() const { return ST; }
  const TriCoreTargetLowering *getTLI() const { return TLI; }

public:
  TriCoreTTIImpl(const TriCoreTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // A load or store advances its pointer without another instruction.
  TTI::AddressingModeKind
  getPreferredAddressingMode(const Loop *L,
                             ScalarEvolution *SE) const override {
    return TTI::AMK_PostIndexed;
  }

  // There are no vector registers.
  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    return ClassID == 1 ? 0 : 16;
  }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_TRICORE_TRICORETARGETTRANSFORMINFO_H
