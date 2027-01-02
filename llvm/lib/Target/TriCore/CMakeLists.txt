add_llvm_component_group(TriCore)

set(LLVM_TARGET_DEFINITIONS TriCore.td)

llvm_tablegen(TriCoreGenAsmMatcher.inc -gen-asm-matcher)
llvm_tablegen(TriCoreGenAsmWriter.inc -gen-asm-writer)
llvm_tablegen(TriCoreGenDAGISel.inc -gen-dag-isel)
llvm_tablegen(TriCoreGenDisassemblerTables.inc -gen-disassembler)
llvm_tablegen(TriCoreGenInstrInfo.inc -gen-instr-info)
llvm_tablegen(TriCoreGenMCCodeEmitter.inc -gen-emitter)
llvm_tablegen(TriCoreGenRegisterInfo.inc -gen-register-info)
llvm_tablegen(TriCoreGenSDNodeInfo.inc -gen-sd-node-info)
llvm_tablegen(TriCoreGenSearchableTables.inc -gen-searchable-tables)
llvm_tablegen(TriCoreGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(TriCoreCommonTableGen)

add_llvm_target(TriCoreCodeGen
  TriCoreAddressRegisters.cpp
  TriCoreAsmPrinter.cpp
  TriCoreFrameLowering.cpp
  TriCoreISelDAGToDAG.cpp
  TriCoreISelLowering.cpp
  TriCoreInstrInfo.cpp
  TriCoreLoopCounters.cpp
  TriCoreMCInstLower.cpp
  TriCoreRegisterInfo.cpp
  TriCoreSelectionDAGInfo.cpp
  TriCoreSubtarget.cpp
  TriCoreTargetMachine.cpp

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  CodeGen
  CodeGenTypes
  Core
  MC
  SelectionDAG
  Support
  Target
  TargetParser
  TriCoreDesc
  TriCoreInfo

  ADD_TO_COMPONENT
  TriCore
  )

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
