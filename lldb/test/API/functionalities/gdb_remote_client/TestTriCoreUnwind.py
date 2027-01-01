"""
Test backtraces through the context save areas (CSAs) of TriCore.
"""

import struct

import lldb
from lldbsuite.test.lldbtest import *
from lldbsuite.test.decorators import *
from lldbsuite.test.gdbclientutils import *
from lldbsuite.test.lldbgdbclient import GDBRemoteTestBase

START, F1, F2, F3, F4, HANDLER, HELPER = (0x80000000 + 16 * i for i in range(7))
AFTER_CALL = 8  # offset of the return address in each function
MIDDLE = 2  # offset of an instruction that does not follow a call
CSA_BASE = 0x70001000
STACK = 0x70000800
UPPER = 1 << 20  # PCXI.UL

# The register order of the 'g' packet. The stub supplies no description.
NUM_REGS = 42
A0, PCXI, PC = 16, 34, 36


def link(index, upper=True):
    """The PCXI value that points to the CSA with this index."""
    addr = CSA_BASE + 64 * index
    return (addr >> 28) << 16 | (addr >> 6 & 0xFFFF) | (UPPER if upper else 0)


def upper(pcxi, return_address, tag):
    """An upper context. D8 to D15 are tag + 8 to tag + 15."""
    d = [tag + n for n in range(8, 16)]
    a = [tag + 0x100 + n for n in range(12, 16)]
    return [pcxi, 0xB80, STACK, return_address] + d[:4] + a + d[4:]


def lower(pcxi, return_address, tag):
    """A lower context. D0 to D7 are tag to tag + 7."""
    d = [tag + n for n in range(8)]
    a = [tag + 0x100 + n for n in range(2, 8)]
    return [pcxi, return_address] + a[:2] + d[:4] + a[2:] + d[4:]


class TriCoreResponder(MockGDBServerResponder):
    def __init__(self, pc, return_address, pcxi, contexts):
        super().__init__()
        self.regs = [0xDEAD0000 + n for n in range(NUM_REGS)]
        self.regs[A0 + 10] = STACK
        self.regs[A0 + 11] = return_address
        self.regs[PCXI] = pcxi
        self.regs[PC] = pc
        self.csas = b"".join(struct.pack("<16I", *c) for c in contexts)

    def qSupported(self, client_supported):
        return "PacketSize=4000"

    def readRegisters(self):
        return struct.pack("<%dI" % NUM_REGS, *self.regs).hex()

    def readRegister(self, register):
        return struct.pack("<I", self.regs[register]).hex()

    def readMemory(self, addr, length):
        offset = addr - CSA_BASE
        if 0 <= offset < len(self.csas):
            return self.csas[offset : offset + length].hex()
        if F1 - 16 <= addr < HELPER + 16:
            code = (b"\0\0\0\0\x6d" + b"\0" * 11) * 7
            return code[addr - START :][:length].hex()
        return "E01"


# f4 was called by f3, f3 by f2, f2 by f1 and f1 by start. None of them uses the
# stack, so all frames have the same CFA.
CALLS = [
    upper(0, 0, 0x1000),
    upper(link(0), START + AFTER_CALL, 0x2000),
    upper(link(1), F1 + AFTER_CALL, 0x3000),
    upper(link(2), F2 + AFTER_CALL, 0x4000),
]
CALL_NAMES = ["f4", "f3", "f2", "f1", "start"]


@skipIfLLVMTargetMissing("TriCore")
class TestTriCoreUnwind(GDBRemoteTestBase):
    def frames(self, *args):
        target = self.createTarget("tricore.yaml")
        self.server.responder = TriCoreResponder(*args)
        process = self.connect(target)
        lldbutil.expect_state_changes(
            self, self.dbg.GetListener(), process, [lldb.eStateStopped]
        )
        return list(process.GetThreadAtIndex(0))

    def check_names(self, frames, names):
        self.assertEqual([f.GetFunctionName() for f in frames], names)

    def check_reg(self, frame, name, value):
        reg = frame.FindRegister(name)
        if value is None:
            self.assertIsNone(reg.GetValue(), name)
        else:
            self.assertEqual(reg.GetValueAsUnsigned(), value, name)

    def test_calls(self):
        frames = self.frames(F4, F3 + AFTER_CALL, link(3), CALLS)
        self.check_names(frames, CALL_NAMES)
        self.assertEqual(frames[1].GetPC(), F3 + AFTER_CALL)
        self.check_reg(frames[1], "a11", F2 + AFTER_CALL)
        self.check_reg(frames[1], "d8", 0x4008)
        self.check_reg(frames[1], "d15", 0x400F)
        self.check_reg(frames[1], "a12", 0x410C)
        self.check_reg(frames[1], "a15", 0x410F)
        self.check_reg(frames[1], "a10", STACK)
        self.check_reg(frames[1], "pcxi", link(2))
        self.check_reg(frames[4], "d8", 0x1008)
        # A call does not keep the lower context, but it keeps the global
        # address registers.
        self.check_reg(frames[1], "d4", None)
        self.check_reg(frames[1], "a4", None)
        self.check_reg(frames[1], "a0", 0xDEAD0000 + A0)

    def test_recursion(self):
        # Only the context tells these frames apart. They have the same
        # function, CFA and PC.
        contexts = CALLS + [
            upper(link(3), F3 + AFTER_CALL, 0x5000),
            upper(link(4), F4 + AFTER_CALL, 0x6000),
            upper(link(5), F4 + AFTER_CALL, 0x7000),
        ]
        frames = self.frames(F4 + AFTER_CALL, F4 + AFTER_CALL, link(6), contexts)
        self.check_names(frames, ["f4"] * 3 + CALL_NAMES)
        self.check_reg(frames[1], "d8", 0x7008)
        self.check_reg(frames[2], "d8", 0x6008)
        self.check_reg(frames[3], "d8", 0x5008)

    def test_interrupt(self):
        # An interrupt stopped f4. The handler saved the lower context and
        # called helper.
        contexts = CALLS + [
            upper(link(3), F3 + AFTER_CALL, 0x5000),
            lower(link(4), F4 + MIDDLE, 0x6000),
            upper(link(5, upper=False), 0, 0x7000),
        ]
        frames = self.frames(HELPER, HANDLER + AFTER_CALL, link(6), contexts)
        self.check_names(frames, ["helper", "handler"] + CALL_NAMES)
        self.assertEqual(frames[2].GetPC(), F4 + MIDDLE)
        self.check_reg(frames[2], "d8", 0x5008)
        self.check_reg(frames[2], "d4", 0x6004)
        self.check_reg(frames[2], "a4", 0x6104)
        self.check_reg(frames[2], "a11", F3 + AFTER_CALL)
        self.check_reg(frames[3], "d4", None)

    def test_trap(self):
        # A trap stopped f4. The handler did not save the lower context, so the
        # lower registers of f4 are unknown.
        contexts = CALLS + [upper(link(3), F3 + AFTER_CALL, 0x5000)]
        frames = self.frames(HANDLER, F4 + MIDDLE, link(4), contexts)
        self.check_names(frames, ["handler"] + CALL_NAMES)
        self.assertEqual(frames[1].GetPC(), F4 + MIDDLE)
        self.check_reg(frames[1], "d8", 0x5008)
        self.check_reg(frames[1], "d4", None)

    def test_trap_at_function_start(self):
        # The address of the first instruction belongs to f4, not to the
        # function before it.
        contexts = CALLS + [upper(link(3), F3 + AFTER_CALL, 0x5000)]
        frames = self.frames(HANDLER, F4, link(4), contexts)
        self.check_names(frames, ["handler"] + CALL_NAMES)

    def test_no_context(self):
        # The start of the program.
        self.check_names(self.frames(F4, F3 + AFTER_CALL, 0, CALLS), ["f4"])

    def check_loop(self, pcxi, contexts):
        frames = self.frames(F4, F3 + AFTER_CALL, pcxi, contexts)
        self.assertLess(len(frames), 5)
        self.assertEqual(frames[0].GetFunctionName(), "f4")

    def test_loop_of_one_context(self):
        self.check_loop(link(0), [upper(link(0), F2 + AFTER_CALL, 0)])

    def test_loop_of_two_contexts(self):
        self.check_loop(
            link(0),
            [
                upper(link(1), F2 + AFTER_CALL, 0),
                upper(link(0), F1 + AFTER_CALL, 0),
            ],
        )

    def test_loop_of_lower_contexts(self):
        pcxi = link(0, upper=False)
        self.check_loop(pcxi, [lower(pcxi, F2 + AFTER_CALL, 0)])
