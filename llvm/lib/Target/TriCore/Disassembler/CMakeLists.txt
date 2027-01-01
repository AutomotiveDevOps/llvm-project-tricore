add_llvm_component_library(LLVMTriCoreDisassembler
  TriCoreDisassembler.cpp

  LINK_COMPONENTS
  MC
  MCDisassembler
  Support
  TriCoreDesc
  TriCoreInfo

  ADD_TO_COMPONENT
  TriCore
  )
