//===-- TriCore.td - TriCore target description ------------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

//===----------------------------------------------------------------------===//
// Features and processors
//
// Chip names such as tc375 resolve to a core in TriCoreTargetParser.
//===----------------------------------------------------------------------===//

def FeatureFPU : SubtargetFeature<"fpu", "HasFPU", "true",
                                  "Single-precision floating-point unit">;
def HasFPU : Predicate<"Subtarget->hasFPU()">,
             AssemblerPredicate<(all_of FeatureFPU), "the floating-point unit">;

def TriCoreNoItineraries : SchedMachineModel {
  let CompleteModel = 0;
}

def : ProcessorModel<"tc162p", TriCoreNoItineraries, [FeatureFPU]>;

//===----------------------------------------------------------------------===//
// Registers and instructions
//===----------------------------------------------------------------------===//

include "TriCoreRegisterInfo.td"
include "TriCoreCallingConv.td"
include "TriCoreInstrFormats.td"
include "TriCoreOperands.td"
include "TriCoreInstrInfo.td"
include "TriCoreCoreRegisters.td"

def TriCoreInstrInfo : InstrInfo;

//===----------------------------------------------------------------------===//
// Target
//===----------------------------------------------------------------------===//

def TriCoreAsmParser : AsmParser {
  let ShouldEmitMatchRegisterName = 1;
}

// The two lengths are two variants, so the order in which they are tried does
// not depend on the order of the match table (TC-MC-008).
def TriCoreShortParserVariant : AsmParserVariant {
  let Variant = 0;
  let Name = "Short";
  let RegisterPrefix = "%";
}
def TriCoreWideParserVariant : AsmParserVariant {
  let Variant = 1;
  let Name = "Wide";
  let RegisterPrefix = "%";
}

def TriCore : Target {
  let InstructionSet = TriCoreInstrInfo;
  let AssemblyParsers = [TriCoreAsmParser];
  let AssemblyParserVariants = [TriCoreShortParserVariant,
                                TriCoreWideParserVariant];
}
