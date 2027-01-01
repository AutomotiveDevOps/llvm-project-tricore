//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_ABI_TRICORE_ABIEABI_TRICORE_H
#define LLDB_SOURCE_PLUGINS_ABI_TRICORE_ABIEABI_TRICORE_H

#include "lldb/Target/ABI.h"
#include "lldb/lldb-private.h"

/// The TriCore EABI, v2.9.
class ABIEABI_tricore : public lldb_private::MCBasedABI {
public:
  ~ABIEABI_tricore() override = default;

  // An interrupt can use the memory below the stack pointer at any time.
  size_t GetRedZoneSize() const override { return 0; }

  bool PrepareTrivialCall(lldb_private::Thread &thread, lldb::addr_t sp,
                          lldb::addr_t function_address,
                          lldb::addr_t return_address,
                          llvm::ArrayRef<lldb::addr_t> args) const override;

  bool GetArgumentValues(lldb_private::Thread &thread,
                         lldb_private::ValueList &values) const override;

  lldb_private::Status
  SetReturnValueObject(lldb::StackFrameSP &frame_sp,
                       lldb::ValueObjectSP &new_value) override;

  lldb::ValueObjectSP
  GetReturnValueObjectImpl(lldb_private::Thread &thread,
                           lldb_private::CompilerType &type) const override;

  lldb::UnwindPlanSP CreateFunctionEntryUnwindPlan() override;
  lldb::UnwindPlanSP CreateDefaultUnwindPlan() override;

  bool RegisterIsVolatile(const lldb_private::RegisterInfo *reg_info) override;

  bool CallFrameAddressIsValid(lldb::addr_t cfa) override {
    return cfa != 0 && (cfa & 3) == 0;
  }

  // CALL saves the registers in a context save area, not on the stack.
  bool FramesCanShareCFA() const override { return true; }

  bool CodeAddressIsValid(lldb::addr_t pc) override {
    return (pc & 1) == 0 && pc <= UINT32_MAX;
  }

  static void Initialize();
  static void Terminate();
  static lldb::ABISP CreateInstance(lldb::ProcessSP process_sp,
                                    const lldb_private::ArchSpec &arch);
  static llvm::StringRef GetPluginNameStatic() { return "eabi-tricore"; }
  llvm::StringRef GetPluginName() override { return GetPluginNameStatic(); }

protected:
  uint32_t GetGenericNum(llvm::StringRef reg) override;

private:
  using lldb_private::MCBasedABI::MCBasedABI;
};

#endif // LLDB_SOURCE_PLUGINS_ABI_TRICORE_ABIEABI_TRICORE_H
