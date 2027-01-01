add_lldb_library(lldbPluginABITriCore PLUGIN
  ABIEABI_tricore.cpp

  LINK_COMPONENTS
    Support
    TargetParser
  LINK_LIBS
    lldbCore
    lldbSymbol
    lldbTarget
    lldbValueObject
  )
