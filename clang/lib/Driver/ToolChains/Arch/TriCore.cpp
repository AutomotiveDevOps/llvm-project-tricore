//===--- TriCore.cpp - TriCore Helpers for Tools ----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "Clang: target
// info, driver, -march, -mcpu, -mabi, builtins"; TC-SEL-003 to TC-SEL-009,
// TC-SEL-013.
//
//===----------------------------------------------------------------------===//

#include "TriCore.h"
#include "clang/Options/Options.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Option/ArgList.h"
#include "llvm/TargetParser/TriCoreTargetParser.h"

using namespace clang::driver;
using namespace clang::driver::tools;
using namespace clang;
using namespace llvm::opt;

std::string tricore::getTriCoreTargetCPU(const ArgList &Args) {
  if (const Arg *A = Args.getLastArg(options::OPT_mcpu_EQ))
    return A->getValue();
  if (const Arg *A = Args.getLastArg(options::OPT_march_EQ)) {
    llvm::TriCore::ArchKind Arch = llvm::TriCore::parseArch(A->getValue());
    llvm::SmallVector<llvm::StringRef, 32> CPUs;
    llvm::TriCore::fillValidCPUList(CPUs);
    for (llvm::StringRef CPU : CPUs)
      if (Arch != llvm::TriCore::ArchKind::Invalid &&
          llvm::TriCore::getCPUArch(CPU) == Arch)
        return CPU.str();
  }
  return "";
}

void tricore::getTriCoreTargetFeatures(const ArgList &Args,
                                       std::vector<llvm::StringRef> &Features) {
  if (const Arg *A = Args.getLastArg(options::OPT_msoft_float,
                                     options::OPT_mhard_float))
    Features.push_back(A->getOption().matches(options::OPT_msoft_float)
                           ? "-fpu"
                           : "+fpu");
}

void tricore::addTriCoreTargetArgs(const Driver &D, const ArgList &Args,
                                   ArgStringList &CmdArgs, bool ForAssembler) {
  const Arg *MArch = Args.getLastArg(options::OPT_march_EQ);
  const Arg *MCPU = Args.getLastArg(options::OPT_mcpu_EQ);
  const Arg *MTune = Args.getLastArg(options::OPT_mtune_EQ);
  auto Reject = [&](const Arg *A) {
    D.Diag(diag::err_drv_unsupported_option_argument)
        << A->getSpelling() << A->getValue();
  };

  // There is no default, because the user has to know what the code runs on.
  if (!MArch && !MCPU && !Args.hasArg(options::OPT_print_supported_cpus))
    D.Diag(diag::err_drv_tricore_no_cpu);

  auto Arch = llvm::TriCore::ArchKind::Invalid;
  if (MArch) {
    Arch = llvm::TriCore::parseArch(MArch->getValue());
    if (Arch == llvm::TriCore::ArchKind::Invalid)
      Reject(MArch);
  }
  if (MCPU) {
    if (llvm::TriCore::resolveCPU(MCPU->getValue()).empty())
      Reject(MCPU);
    else if (Arch != llvm::TriCore::ArchKind::Invalid &&
             llvm::TriCore::getCPUArch(MCPU->getValue()) != Arch)
      D.Diag(diag::err_drv_tricore_arch_mismatch)
          << MCPU->getAsString(Args) << MArch->getAsString(Args);
  }
  if (MTune) {
    if (llvm::TriCore::resolveCPU(MTune->getValue()).empty())
      Reject(MTune);
    // The assembler has no scheduling.
    if (!ForAssembler) {
      CmdArgs.push_back("-tune-cpu");
      CmdArgs.push_back(MTune->getValue());
    }
  }

  for (const Arg *A : Args.filtered(options::OPT_mabi_EQ)) {
    A->claim();
    if (llvm::StringRef(A->getValue()) != "eabi")
      Reject(A);
  }
  CmdArgs.push_back("-target-abi");
  CmdArgs.push_back("eabi");
}
