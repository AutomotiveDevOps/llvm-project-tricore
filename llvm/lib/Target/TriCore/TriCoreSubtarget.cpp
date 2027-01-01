//===-- TriCoreSubtarget.cpp - TriCore subtarget --------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreSubtarget.h"
#include "MCTargetDesc/TriCoreMCTargetDesc.h"

using namespace llvm;

#define DEBUG_TYPE "tricore-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "TriCoreGenSubtargetInfo.inc"

TriCoreSubtarget::TriCoreSubtarget(const Triple &TT, StringRef CPU,
                                   StringRef FS, const TargetMachine &TM)
    : TriCoreGenSubtargetInfo(TT, CPU, /*TuneCPU=*/CPU, FS),
      InstrInfo(initialize(CPU, FS)), TLInfo(TM, *this) {}
