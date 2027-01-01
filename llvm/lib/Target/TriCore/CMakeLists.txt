add_llvm_component_group(TriCore)

set(LLVM_TARGET_DEFINITIONS TriCore.td)

llvm_tablegen(TriCoreGenAsmMatcher.inc -gen-asm-matcher)
llvm_tablegen(TriCoreGenAsmWriter.inc -gen-asm-writer)
llvm_tablegen(TriCoreGenDisassemblerTables.inc -gen-disassembler)
llvm_tablegen(TriCoreGenInstrInfo.inc -gen-instr-info)
llvm_tablegen(TriCoreGenMCCodeEmitter.inc -gen-emitter)
llvm_tablegen(TriCoreGenRegisterInfo.inc -gen-register-info)
llvm_tablegen(TriCoreGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(TriCoreCommonTableGen)

add_llvm_target(TriCoreCodeGen
  TriCoreTargetMachine.cpp

  LINK_COMPONENTS
  CodeGen
  CodeGenTypes
  Core
  MC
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
