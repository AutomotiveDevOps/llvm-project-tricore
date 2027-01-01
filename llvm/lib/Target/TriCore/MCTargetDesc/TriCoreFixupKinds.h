//===-- TriCoreFixupKinds.h - TriCore fixups --------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_TRICORE_MCTARGETDESC_TRICOREFIXUPKINDS_H
#define LLVM_LIB_TARGET_TRICORE_MCTARGETDESC_TRICOREFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm::TriCore {

// The instruction format decides where the bits go, so there is one fixup for
// each pair of relocation and format.
enum Fixups {
  // B format, 24-bit PC-relative and absolute branches.
  fixup_tricore_rel24 = FirstTargetFixupKind,
  fixup_tricore_abs24,
  // BRC, BRN and BRR formats.
  fixup_tricore_rel15,
  // 16-bit branches. These have no relocation and are relaxed instead.
  fixup_tricore_rel8,
  fixup_tricore_rel4,
  fixup_tricore_rel5,
  fixup_tricore_rel4far,
  fixup_tricore_rel4loop,
  // ABS and ABSB formats.
  fixup_tricore_18abs,
  // RLC format.
  fixup_tricore_hi,
  fixup_tricore_lo,
  // BOL format.
  fixup_tricore_lo2,
  fixup_tricore_16sm,
  // BO format.
  fixup_tricore_10sm,

  LastTargetFixupKind,
  NumTargetFixupKinds = LastTargetFixupKind - FirstTargetFixupKind,

  // For operands that accept no symbol.
  NoFixup = FK_NONE
};

// Relocation specifiers, written in front of a symbol as in "hi:symbol".
enum Specifier { S_None, S_HI, S_LO, S_SM };

} // namespace llvm::TriCore

#endif // LLVM_LIB_TARGET_TRICORE_MCTARGETDESC_TRICOREFIXUPKINDS_H
