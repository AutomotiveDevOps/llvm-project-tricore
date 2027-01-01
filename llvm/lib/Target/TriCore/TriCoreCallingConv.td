//===-- TriCoreCallingConv.td - Calling convention ---------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Arguments and return values are assigned in TriCoreISelLowering.cpp, because
// 64-bit values need an even register pair.
//
// Reference: TriCore EABI v2.9, 2.2.1.5; TC-ABI-009.
//
//===----------------------------------------------------------------------===//

// CALL saves the upper context and RET restores it, so these registers keep
// their value without any code in the called function. The system global
// registers A0, A1, A8 and A9 are never written.
def CSR : CalleeSavedRegs<(add (sequence "D%u", 8, 15), E8, E10, E12, E14,
                               A10, A12, A13, A14, A15, P12, P14,
                               A0, A1, A8, A9, P0, P8)>;
