//===-- TriCoreInstrInfo.td - TriCore instructions ---------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

defm : RemapAllTargetPseudoPointerOperands<AR>;

include "TriCoreInstrEncodings.td"

// The name that GNU tools use.
def : MnemonicAlias<"crc32", "crc32b.w">;

include "TriCoreInstrPatterns.td"
