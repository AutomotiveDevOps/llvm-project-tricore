//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_ARCHITECTURE_TRICORE_ARCHITECTURETRICORE_H
#define LLDB_SOURCE_PLUGINS_ARCHITECTURE_TRICORE_ARCHITECTURETRICORE_H

#include "lldb/Core/Architecture.h"

namespace lldb_private {

class ArchitectureTriCore : public Architecture {
public:
  static llvm::StringRef GetPluginNameStatic() { return "tricore"; }
  static void Initialize();
  static void Terminate();

  llvm::StringRef GetPluginName() override { return GetPluginNameStatic(); }

  void OverrideStopInfo(Thread &thread) const override {}

  /// The context save area of the upper context. Without it, recursive calls of
  /// a function that does not use the stack would look like one frame.
  lldb::addr_t GetRegisterSaveArea(Process &process,
                                   RegisterContext &reg_context) const override;

  /// Find the registers of the caller in the context save areas.
  lldb::UnwindPlanSP GetArchitectureUnwindPlan(
      Thread &thread, RegisterContextUnwind *regctx,
      std::shared_ptr<const UnwindPlan> current_unwindplan) override;

private:
  static std::unique_ptr<Architecture> Create(const ArchSpec &arch);
  ArchitectureTriCore() = default;
};

} // namespace lldb_private

#endif // LLDB_SOURCE_PLUGINS_ARCHITECTURE_TRICORE_ARCHITECTURETRICORE_H
