//===- TriCoreTargetParser.h - Parser for TriCore names ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_TARGETPARSER_TRICORETARGETPARSER_H
#define LLVM_TARGETPARSER_TRICORETARGETPARSER_H

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Compiler.h"

namespace llvm {
template <typename T> class SmallVectorImpl;

namespace TriCore {

enum class ArchKind {
  Invalid,
#define TRICORE_ARCH(NAME, ENUM) ENUM,
#include "llvm/TargetParser/TriCoreTargetParser.def"
};

/// Return the ISA called \p Arch, or Invalid. Names are matched exactly.
LLVM_ABI ArchKind parseArch(StringRef Arch);

LLVM_ABI StringRef getArchName(ArchKind Arch);

/// Return the CPU that \p Name stands for, which is \p Name itself for a CPU.
/// The result is empty when \p Name is not a CPU, chip or chip family.
LLVM_ABI StringRef resolveCPU(StringRef Name);

/// Return the ISA of the CPU, chip or chip family \p Name, or Invalid.
LLVM_ABI ArchKind getCPUArch(StringRef Name);

/// Return true if \p Name is one exact chip, not a CPU or a chip family.
LLVM_ABI bool isChip(StringRef Name);

LLVM_ABI void fillValidArchList(SmallVectorImpl<StringRef> &Values);
LLVM_ABI void fillValidCPUList(SmallVectorImpl<StringRef> &Values);

} // namespace TriCore
} // namespace llvm

#endif // LLVM_TARGETPARSER_TRICORETARGETPARSER_H
