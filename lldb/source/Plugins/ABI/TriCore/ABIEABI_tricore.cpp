//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "LLDB"; TC-ABI-017.
//
//===----------------------------------------------------------------------===//

#include "ABIEABI_tricore.h"

#include "lldb/Core/PluginManager.h"
#include "lldb/Symbol/UnwindPlan.h"
#include "lldb/Target/Process.h"
#include "lldb/Target/RegisterContext.h"
#include "lldb/Target/StackFrame.h"
#include "lldb/Target/Thread.h"
#include "lldb/Utility/DataBufferHeap.h"
#include "lldb/Utility/DataExtractor.h"
#include "lldb/Utility/RegisterValue.h"
#include "lldb/ValueObject/ValueObjectConstResult.h"

#include "llvm/ADT/StringSwitch.h"
#include "llvm/Support/Endian.h"
#include "llvm/TargetParser/Triple.h"

using namespace lldb;
using namespace lldb_private;

LLDB_PLUGIN_DEFINE_ADV(ABIEABI_tricore, ABITriCore)

// The DWARF numbers of the EABI, table 4-9.
enum { dwarf_a10 = 26, dwarf_a11 = 27, dwarf_pc = 42 };

bool ABIEABI_tricore::PrepareTrivialCall(Thread &thread, addr_t sp,
                                         addr_t function_address,
                                         addr_t return_address,
                                         llvm::ArrayRef<addr_t> args) const {
  // RET restores a context that only a CALL instruction saves. Without that
  // context a return would replace the registers of the stopped function.
  return false;
}

bool ABIEABI_tricore::GetArgumentValues(Thread &thread,
                                        ValueList &values) const {
  return false;
}

Status ABIEABI_tricore::SetReturnValueObject(StackFrameSP &frame_sp,
                                             ValueObjectSP &new_value) {
  return Status::FromErrorString(
      "setting a return value is not supported for TriCore");
}

// EABI, 2.2.3: pointers are in A2. Every other value of up to 64 bits is in D2
// or D2/D3, including structures. The place of a larger structure is unknown
// after the return.
ValueObjectSP
ABIEABI_tricore::GetReturnValueObjectImpl(Thread &thread,
                                          CompilerType &type) const {
  RegisterContextSP reg_ctx = thread.GetRegisterContext();
  if (!type || !reg_ctx)
    return {};
  const uint64_t size =
      llvm::expectedToOptional(type.GetByteSize(&thread)).value_or(0);
  if (size == 0 || size > 8)
    return {};

  const bool in_address_register =
      type.IsPointerType() || type.IsReferenceType();
  const char *names[] = {in_address_register ? "a2" : "d2", "d3"};
  uint8_t bytes[8] = {};
  for (unsigned i = 0; i * 4 < size; ++i) {
    const RegisterInfo *info = reg_ctx->GetRegisterInfoByName(names[i]);
    RegisterValue value;
    if (!info || !reg_ctx->ReadRegister(info, value))
      return {};
    llvm::support::endian::write32le(bytes + 4 * i, value.GetAsUInt32());
  }
  DataExtractor data(std::make_shared<DataBufferHeap>(bytes, size),
                     eByteOrderLittle, 4);
  return ValueObjectConstResult::Create(thread.GetStackFrameAtIndex(0).get(),
                                        type, "", data);
}

// These plans describe one frame without the context save areas. The caller's
// other registers come from ArchitectureTriCore, which reads those areas.
static UnwindPlanSP CreatePlan(const char *name) {
  UnwindPlan::Row row;
  row.GetCFAValue().SetIsRegisterPlusOffset(dwarf_a10, 0);
  row.SetRegisterLocationToRegister(dwarf_pc, dwarf_a11, true);
  row.SetRegisterLocationToIsCFAPlusOffset(dwarf_a10, 0, true);
  row.SetUnspecifiedRegistersAreUndefined(true);

  auto plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  plan_sp->AppendRow(std::move(row));
  plan_sp->SetSourceName(name);
  plan_sp->SetSourcedFromCompiler(eLazyBoolNo);
  return plan_sp;
}

UnwindPlanSP ABIEABI_tricore::CreateFunctionEntryUnwindPlan() {
  return CreatePlan("tricore at-func-entry default");
}

UnwindPlanSP ABIEABI_tricore::CreateDefaultUnwindPlan() {
  UnwindPlanSP plan_sp = CreatePlan("tricore default unwind plan");
  plan_sp->SetUnwindPlanValidAtAllInstructions(eLazyBoolNo);
  return plan_sp;
}

// A call keeps the upper context and the four global address registers.
bool ABIEABI_tricore::RegisterIsVolatile(const RegisterInfo *reg_info) {
  return llvm::StringSwitch<bool>(reg_info->name)
      .Cases({"d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7"}, true)
      .Cases({"a2", "a3", "a4", "a5", "a6", "a7"}, true)
      .Default(false);
}

uint32_t ABIEABI_tricore::GetGenericNum(llvm::StringRef name) {
  // The arguments have no generic numbers, because the register of an argument
  // depends on its type.
  return llvm::StringSwitch<uint32_t>(name)
      .Case("pc", LLDB_REGNUM_GENERIC_PC)
      .Case("a10", LLDB_REGNUM_GENERIC_SP)
      .Case("a11", LLDB_REGNUM_GENERIC_RA)
      .Case("a14", LLDB_REGNUM_GENERIC_FP)
      .Case("psw", LLDB_REGNUM_GENERIC_FLAGS)
      .Default(LLDB_INVALID_REGNUM);
}

ABISP ABIEABI_tricore::CreateInstance(ProcessSP process_sp,
                                      const ArchSpec &arch) {
  if (arch.GetMachine() != llvm::Triple::tricore)
    return {};
  return ABISP(
      new ABIEABI_tricore(std::move(process_sp), MakeMCRegisterInfo(arch)));
}

void ABIEABI_tricore::Initialize() {
  PluginManager::RegisterPlugin(GetPluginNameStatic(), "TriCore EABI",
                                CreateInstance);
}

void ABIEABI_tricore::Terminate() {
  PluginManager::UnregisterPlugin(CreateInstance);
}
