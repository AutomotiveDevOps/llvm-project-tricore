add_llvm_component_library(LLVMTriCoreAsmParser
  TriCoreAsmParser.cpp

  LINK_COMPONENTS
  MC
  MCParser
  Support
  TriCoreDesc
  TriCoreInfo

  ADD_TO_COMPONENT
  TriCore
  )
