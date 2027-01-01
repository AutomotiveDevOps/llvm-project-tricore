//===--- TriCore.h - TriCore-specific Tool Helpers --------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_ARCH_TRICORE_H
#define LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_ARCH_TRICORE_H

#include "clang/Driver/Driver.h"
#include "llvm/Option/Option.h"
#include <string>
#include <vector>

namespace clang {
namespace driver {
namespace tools {
namespace tricore {

/// Get the name from -mcpu, or else the core that -march selects. The result is
/// empty if there is neither.
std::string getTriCoreTargetCPU(const llvm::opt::ArgList &Args);

/// -msoft-float turns off the FPU. Both settings have the same ABI.
void getTriCoreTargetFeatures(const llvm::opt::ArgList &Args,
                              std::vector<llvm::StringRef> &Features);

/// Check -march, -mcpu, -mtune and -mabi, and add the options that the compiler
/// and the assembler share.
void addTriCoreTargetArgs(const Driver &D, const llvm::opt::ArgList &Args,
                          llvm::opt::ArgStringList &CmdArgs, bool ForAssembler);

} // end namespace tricore
} // end namespace tools
} // end namespace driver
} // end namespace clang

#endif // LLVM_CLANG_LIB_DRIVER_TOOLCHAINS_ARCH_TRICORE_H
