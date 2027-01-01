//===-- TriCoreMachineFunctionInfo.h - Per-function data --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TRICORE_TRICOREMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_TRICORE_TRICOREMACHINEFUNCTIONINFO_H

#include "llvm/ADT/StringSwitch.h"
#include "llvm/CodeGen/MachineFunction.h"

namespace llvm {

class TriCoreMachineFunctionInfo : public MachineFunctionInfo {
public:
  /// Who saves the lower context of the code that a handler interrupts.
  ///
  /// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and
  /// trap handlers"; TC-ABI-012.
  enum class HandlerKind {
    None,
    Vector,    // The code at the vector: "interrupt"="vector".
    Interrupt, // The function: "interrupt"="save".
    Trap,      // The function, and D15 has the TIN: "interrupt"="trap".
    Invalid,
  };

private:
  HandlerKind Handler;
  // The first variable argument on the stack.
  int VarArgsFrameIndex = 0;

public:
  TriCoreMachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI)
      : Handler(StringSwitch<HandlerKind>(
                    F.getFnAttribute("interrupt").getValueAsString())
                    .Case("vector", HandlerKind::Vector)
                    .Case("save", HandlerKind::Interrupt)
                    .Case("trap", HandlerKind::Trap)
                    .Default(F.hasFnAttribute("interrupt")
                                 ? HandlerKind::Invalid
                                 : HandlerKind::None)) {}

  MachineFunctionInfo *
  clone(BumpPtrAllocator &Allocator, MachineFunction &DestMF,
        const DenseMap<MachineBasicBlock *, MachineBasicBlock *> &Src2DstMBB)
      const override {
    return DestMF.cloneInfo<TriCoreMachineFunctionInfo>(*this);
  }

  HandlerKind getHandlerKind() const { return Handler; }
  bool isHandler() const { return Handler != HandlerKind::None; }

  int getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(int FI) { VarArgsFrameIndex = FI; }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_TRICORE_TRICOREMACHINEFUNCTIONINFO_H
