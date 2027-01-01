add_lldb_library(lldbPluginArchitectureTriCore PLUGIN
  ArchitectureTriCore.cpp

  LINK_COMPONENTS
    Support
  LINK_LIBS
    lldbCore
    lldbSymbol
    lldbTarget
    lldbUtility
  )
