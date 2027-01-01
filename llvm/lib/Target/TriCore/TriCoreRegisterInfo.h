//===-- TriCoreRegisterInfo.h - TriCore register information ----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TRICORE_TRICOREREGISTERINFO_H
#define LLVM_LIB_TARGET_TRICORE_TRICOREREGISTERINFO_H

#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_REGINFO_HEADER
#include "TriCoreGenRegisterInfo.inc"

namespace llvm {

class TriCoreRegisterInfo : public TriCoreGenRegisterInfo {
public:
  TriCoreRegisterInfo();

  const MCPhysReg *getCalleeSavedRegs(const MachineFunction *MF) const override;
  const uint32_t *getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID CC) const override;
  BitVector getReservedRegs(const MachineFunction &MF) const override;

  bool requiresRegisterScavenging(const MachineFunction &MF) const override {
    return true;
  }
  bool requiresFrameIndexScavenging(const MachineFunction &MF) const override {
    return true;
  }
  bool eliminateFrameIndex(MachineBasicBlock::iterator II, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS = nullptr) const override;

  Register getFrameRegister(const MachineFunction &MF) const override;
  /// The register that addresses local variables when the stack pointer moves
  /// and the frame is realigned.
  bool hasBasePointer(const MachineFunction &MF) const;
  Register getBaseRegister() const;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_TRICORE_TRICOREREGISTERINFO_H
