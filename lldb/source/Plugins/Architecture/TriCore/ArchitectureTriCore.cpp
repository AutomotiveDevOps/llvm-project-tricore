//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A call, an interrupt and a trap save the upper context of the running code in
// a context save area (CSA). PCXI points to the newest area, and the first word
// of each area is the PCXI of the code before it. See the TriCore TC1.6.2 core
// architecture manual, volume 1, chapter 4.
//
// Reference: plans/20270101_020043_tricore-llvm-backend.md, "LLDB"; TC-ABI-017,
// TC-DBG-003.
//
//===----------------------------------------------------------------------===//

#include "ArchitectureTriCore.h"

#include "lldb/Core/PluginManager.h"
#include "lldb/Symbol/UnwindPlan.h"
#include "lldb/Target/Process.h"
#include "lldb/Target/RegisterContextUnwind.h"
#include "lldb/Target/Thread.h"
#include "lldb/Utility/ArchSpec.h"
#include "lldb/Utility/RegisterValue.h"

#include "llvm/Support/Endian.h"

using namespace lldb_private;
using namespace lldb;

LLDB_PLUGIN_DEFINE(ArchitectureTriCore)

// The DWARF numbers of the EABI, table 4-9.
static constexpr uint32_t D(unsigned n) { return n; }
static constexpr uint32_t A(unsigned n) { return 16 + n; }
static constexpr uint32_t PSW = 40, PCXI = 41, PC = 42;

// The registers in the words of a saved context. In a lower context the second
// word is A11, which holds the return address of the code that saved it.
static constexpr uint32_t kUpper[16] = {
    PCXI,  PSW,   A(10), A(11), D(8),  D(9),  D(10), D(11),
    A(12), A(13), A(14), A(15), D(12), D(13), D(14), D(15)};
static constexpr uint32_t kLower[16] = {PCXI, A(11), A(2), A(3), D(0), D(1),
                                        D(2), D(3),  A(4), A(5), A(6), A(7),
                                        D(4), D(5),  D(6), D(7)};

// A handler saves its lower context once. The limit ends a damaged list.
static constexpr unsigned kMaxLowerContexts = 16;

void ArchitectureTriCore::Initialize() {
  PluginManager::RegisterPlugin(GetPluginNameStatic(),
                                "TriCore-specific algorithms",
                                &ArchitectureTriCore::Create);
}

void ArchitectureTriCore::Terminate() {
  PluginManager::UnregisterPlugin(&ArchitectureTriCore::Create);
}

std::unique_ptr<Architecture>
ArchitectureTriCore::Create(const ArchSpec &arch) {
  if (arch.GetMachine() != llvm::Triple::tricore)
    return nullptr;
  return std::unique_ptr<Architecture>(new ArchitectureTriCore());
}

// The address of the context that a PCXI value points to, or 0.
static addr_t GetContextAddress(uint32_t pcxi) {
  return (pcxi >> 16 & 0xf) << 28 | (pcxi & 0xffff) << 6;
}

static bool IsUpperContext(uint32_t pcxi) { return pcxi >> 20 & 1; }

static std::optional<uint32_t> ReadRegister(RegisterContext &regctx,
                                            uint32_t dwarf_num) {
  const uint32_t num =
      regctx.ConvertRegisterKindToRegisterNumber(eRegisterKindDWARF, dwarf_num);
  const RegisterInfo *info = regctx.GetRegisterInfoAtIndex(num);
  RegisterValue value;
  if (!info || !regctx.ReadRegister(info, value))
    return std::nullopt;
  return value.GetAsUInt32();
}

static std::optional<uint32_t> ReadWord(Process &process, addr_t addr) {
  uint8_t bytes[4];
  Status error;
  if (process.ReadMemory(addr, bytes, 4, error) != 4)
    return std::nullopt;
  return llvm::support::endian::read32le(bytes);
}

// Move PCXI past the lower contexts and return the address of the oldest one,
// or 0. Lower contexts belong to the handler itself. The oldest one has the
// values at its start, which are also those of the interrupted code.
static addr_t SkipLowerContexts(Process &process,
                                std::optional<uint32_t> &pcxi) {
  addr_t lower = 0;
  for (unsigned i = 0; i < kMaxLowerContexts && pcxi &&
                       GetContextAddress(*pcxi) && !IsUpperContext(*pcxi);
       ++i) {
    lower = GetContextAddress(*pcxi);
    pcxi = ReadWord(process, lower);
  }
  return lower;
}

addr_t
ArchitectureTriCore::GetRegisterSaveArea(Process &process,
                                         RegisterContext &reg_context) const {
  std::optional<uint32_t> pcxi = ReadRegister(reg_context, PCXI);
  SkipLowerContexts(process, pcxi);
  return pcxi ? GetContextAddress(*pcxi) : LLDB_INVALID_ADDRESS;
}

// True if the list comes back to the same area within a few steps. The limit
// keeps the number of memory reads small, because a slow probe does each one.
static bool IsDamagedList(Process &process, addr_t start, uint32_t link) {
  for (unsigned i = 0; i < 4; ++i) {
    const addr_t addr = GetContextAddress(link);
    if (addr == start)
      return true;
    std::optional<uint32_t> next =
        addr ? ReadWord(process, addr) : std::nullopt;
    if (!next)
      return false;
    link = *next;
  }
  return false;
}

// True if the instruction before the return address is a call, a linked jump or
// a system call. Otherwise an interrupt or a trap stopped the code there. The
// bytes before an interrupted instruction can look like a call by chance. Then
// the only effect is that the line of the previous instruction is shown.
static bool FollowsCall(Process &process, addr_t return_address) {
  std::optional<uint32_t> word = ReadWord(process, return_address - 4);
  if (!word)
    return true;
  if ((*word >> 16 & 0xff) == 0x5c) // 16-bit CALL
    return true;
  switch (*word & 0xff) {
  case 0x6d: // CALL
  case 0xed: // CALLA
  case 0x61: // FCALL
  case 0xe1: // FCALLA
  case 0x5d: // JL
  case 0xdd: // JLA
    return true;
  case 0x2d: // CALLI, FCALLI, JLI
    return (*word >> 20 & 0xff) <= 2;
  case 0xad: // SYSCALL
    return (*word >> 21 & 0x7f) == 4;
  default:
    return false;
  }
}

// Use the distance to the CFA if it fits, so that the register can be written.
static void SetSavedAt(UnwindPlan::Row &row, uint32_t reg, addr_t addr,
                       addr_t cfa, Process &process) {
  const int64_t offset = static_cast<int64_t>(addr - cfa);
  if (llvm::isInt<32>(offset))
    row.SetRegisterLocationToAtCFAPlusOffset(reg, offset, true);
  else if (std::optional<uint32_t> value = ReadWord(process, addr))
    row.SetRegisterLocationToIsConstant(reg, *value, true);
  else
    row.SetRegisterLocationToUndefined(reg, true, false);
}

UnwindPlanSP ArchitectureTriCore::GetArchitectureUnwindPlan(
    Thread &thread, RegisterContextUnwind *regctx,
    std::shared_ptr<const UnwindPlan> current_unwindplan) {
  ProcessSP process_sp = thread.GetProcess();
  addr_t cfa;
  if (!process_sp || !regctx->GetCFA(cfa))
    return {};
  Process &process = *process_sp;

  UnwindPlan::Row row;
  row.GetCFAValue().SetIsConstant(cfa);
  row.SetUnspecifiedRegistersAreUndefined(true);
  // The global address registers are in no context.
  for (unsigned n : {0, 1, 8, 9})
    row.SetRegisterLocationToSame(A(n), false);

  bool interrupted = false;
  std::optional<uint32_t> pcxi = ReadRegister(*regctx, PCXI);
  if (!pcxi) {
    // The stub does not supply PCXI. The caller is known, but not its caller.
    row.SetRegisterLocationToRegister(PC, A(11), true);
    row.SetRegisterLocationToIsCFAPlusOffset(A(10), 0, true);
  } else {
    const addr_t lower = SkipLowerContexts(process, pcxi);
    if (!pcxi)
      return {};
    const addr_t upper = GetContextAddress(*pcxi);
    const std::optional<uint32_t> link = upper && IsUpperContext(*pcxi)
                                             ? ReadWord(process, upper)
                                             : std::nullopt;
    if (!link || IsDamagedList(process, upper, *link)) {
      // The start of the program, or a damaged list.
      row.SetRegisterLocationToUndefined(PC, true, false);
    } else {
      for (unsigned i = 0; i < 16; ++i)
        SetSavedAt(row, kUpper[i], upper + 4 * i, cfa, process);
      std::optional<uint32_t> return_address;
      if (lower) {
        for (unsigned i = 2; i < 16; ++i)
          SetSavedAt(row, kLower[i], lower + 4 * i, cfa, process);
        SetSavedAt(row, PC, lower + 4, cfa, process);
        return_address = ReadWord(process, lower + 4);
      } else {
        row.SetRegisterLocationToRegister(PC, A(11), true);
        return_address = ReadRegister(*regctx, A(11));
      }
      interrupted = return_address && !FollowsCall(process, *return_address);
    }
  }

  auto plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  plan_sp->AppendRow(std::move(row));
  plan_sp->SetSourceName("TriCore context save area");
  plan_sp->SetSourcedFromCompiler(eLazyBoolNo);
  plan_sp->SetUnwindPlanValidAtAllInstructions(eLazyBoolYes);
  plan_sp->SetUnwindPlanForSignalTrap(interrupted ? eLazyBoolYes : eLazyBoolNo);
  return plan_sp;
}
