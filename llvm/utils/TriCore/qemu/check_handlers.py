#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Interrupt random C programs on QEMU with compiled handlers.

The machine has no interrupt source. This script stops the program at random
instructions through the GDB port and does what the hardware does to enter an
interrupt or trap (volume 1 of the core architecture manual, 5.1.3 and 6.2.5).
It respects ICR.IE and ICR.CCPN, so only a handler that starts with BISR is
interrupted itself. Most handlers run another random program.

When a handler returns, all registers and the list of free contexts must be as
before. At the end, the results of both programs must be right. The program also
contains SYSCALL instructions, for which QEMU enters a trap handler by itself.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
handlers"; TC-ABI-013, TC-HW-006.
"""

import argparse
import concurrent.futures
import os
import random
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time

import gen_program
from run_differential import BARE, CASES, CFLAGS, HERE, PROTOTYPE, RUNTIME
from run_differential import TARGET_MAIN, inputs, run, write

LEVELS = ["-O0", "-O1", "-O2", "-Os"]
MAX_WORK = 150  # handlers that run the other program
# The registers of QEMU's GDB stub after D0 to D15 and A0 to A15.
LCX, FCX, PCXI, PSW, PC, ICR, ISP, BTV = range(32, 40)
D15, A10, A11 = 15, 16 + 10, 16 + 11
IE = 1 << 15

HOST_MAIN = """#include <stdio.h>
unsigned work(unsigned, unsigned, unsigned long long);
int main(void) {
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++)
    printf("%u\\n", test(t[i].x, t[i].y, t[i].z));
  for (unsigned i = 0; i < WORK; i++)
    printf("%u\\n", work(i * 77777u, ~i, i * 0x123456789abull));
}
"""

HANDLERS = """
unsigned work(unsigned, unsigned, unsigned long long);
static const unsigned want[] = {WANT};
volatile unsigned works, entries, traps, tins, errors, in[8];
volatile unsigned long long out;

static inline __attribute__((always_inline)) void full(void) {
  unsigned i = works++;
  /* A nested handler also counts. */
  __atomic_fetch_add(&entries, 1, __ATOMIC_RELAXED);
  if (work(i * 77777u, ~i, i * 0x123456789abull) != want[i]) errors++;
}
/* No call, but many registers of the lower context. */
static inline __attribute__((always_inline)) void leaf(void) {
  unsigned a = in[0], b = in[1], c = in[2], d = in[3], e = in[4], f = in[5];
  volatile unsigned *p = in, *q = &in[a & 7];
  /* A nested handler also counts. */
  __atomic_fetch_add(&entries, 1, __ATOMIC_RELAXED);
  out = (unsigned long long)a * b + (unsigned long long)c * d;
  *q = (a ^ e) + (float)f;
  p[e & 7] = b - c + d * f;
}

#define VECTOR __attribute__((interrupt_handler))
#define SAVE __attribute__((tricore_interrupt))
#define NEST(n) __attribute__((tricore_interrupt(n)))
#define TRAP __attribute__((tricore_trap))
VECTOR void full_vector_c(unsigned tin) { traps++; tins += tin; full(); }
VECTOR void leaf_vector_c(unsigned tin) { traps++; tins += tin; leaf(); }
SAVE void full_save(void) { full(); }
SAVE void leaf_save(void) { leaf(); }
NEST(50) void full_nest(void) { full(); }
NEST(200) void leaf_nest(void) { leaf(); }
TRAP void full_trap(unsigned tin) { traps++; tins += tin; full(); }
TRAP void leaf_trap(unsigned tin) { traps++; tins += tin; leaf(); }

/* The code at the vector of iLLD. */
#define ENTRY(name) __asm__(".text\\n.globl " #name "\\n" #name ":\\n" \\
  "svlcx\\n mov %d4, %d15\\n movh.a %a14, hi:" #name "_c\\n" \\
  "lea %a14, [%a14]lo:" #name "_c\\n ji %a14\\n");
ENTRY(full_vector)
ENTRY(leaf_vector)

__asm__(".p2align 8\\n.globl trap_table\\ntrap_table:\\n"
        ".rept 6\\n.p2align 5\\n j unexpected_trap\\n.endr\\n"
        ".p2align 5\\n j " SYSCALL_HANDLER "\\n"
        ".p2align 5\\n.globl unexpected_trap\\nunexpected_trap: j unexpected_trap\\n");
"""
SYSCALL = """
#ifdef __tricore__
/* QEMU 10.2.1 loads the TIN into D15 before it saves the upper context, so D15
   is lost. The manual has the other order (volume 1, 6.2.5). */
#define SYSCALL() __asm__ volatile("syscall 5" : : : "d15")
#else
#define SYSCALL() (void)0
#endif
"""


class Failure(Exception):
    pass


class Machine:
    """A program on QEMU, stopped at its first instruction."""

    def __init__(self, qemu, elf, path):
        command = [qemu, "-M", "tricore_testboard", "-cpu", "tc37x", "-display", "none"]
        command += ["-monitor", "none", "-serial", "none", "-kernel", elf, "-S"]
        command += ["-chardev", f"socket,path={path},server=on,wait=off,id=gdb"]
        command += ["-gdb", "chardev:gdb"]
        null = subprocess.DEVNULL
        self.process = subprocess.Popen(command, stdin=null, stdout=null, stderr=null)
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.settimeout(30)
        self.data = b""
        for _ in range(1000):
            try:
                self.socket.connect(path)
                break
            except OSError:
                time.sleep(0.01)
        os.remove(path)
        self.command("qSupported")

    def close(self):
        self.process.kill()
        self.process.wait()
        self.socket.close()

    def command(self, text):
        data = text.encode()
        self.socket.sendall(b"$%s#%02x" % (data, sum(data) & 255))
        while not (m := re.search(rb"\$([^#]*)#..", self.data, re.S)):
            more = self.socket.recv(65536)
            if not more:
                raise Failure("QEMU ended")
            self.data += more
        self.data = self.data[m.end() :]
        self.socket.sendall(b"+")
        return m[1].decode("latin1")

    def registers(self):
        data = bytes.fromhex(self.command("g"))
        values = list(struct.unpack(f"<{len(data) // 4}I", data))
        # QEMU 10.2.1 also sets bit 8 when it enables interrupts. Keep IE and CCPN.
        values[ICR] &= IE | 0xFF
        return values

    def set_registers(self, values):
        self.command("G" + struct.pack(f"<{len(values)}I", *values).hex())

    def read(self, address):
        return int.from_bytes(bytes.fromhex(self.command(f"m{address:x},4")), "little")

    def write(self, address, words):
        data = struct.pack(f"<{len(words)}I", *words)
        self.command(f"M{address:x},{len(data):x}:{data.hex()}")

    def set_breakpoint(self, address, enable=True):
        self.command(f"{'Z' if enable else 'z'}0,{address:x},2")


def step_over(machine, address):
    machine.set_breakpoint(address, False)
    machine.command("s")
    machine.set_breakpoint(address)


def enter(machine, before, handler, priority, tin):
    """Enter a handler like the hardware. A trap has a TIN and no priority."""
    r = list(before)
    link = r[FCX] & 0xFFFFF
    area = (link >> 16) << 28 | (link & 0xFFFF) << 6
    following = machine.read(area)
    saved = [r[PCXI], r[PSW], r[A10], r[A11], *r[8:12], *r[28:32], *r[12:16]]
    machine.write(area, saved)
    enabled = r[ICR] >> 15 & 1
    r[PCXI] = (r[ICR] & 0xFF) << 22 | enabled << 21 | 1 << 20 | link
    r[FCX] = r[FCX] & ~0xFFFFF | following & 0xFFFFF
    if not r[PSW] & 1 << 9:
        r[A10] = r[ISP]
    # Supervisor mode, interrupt stack, protection set 0, call depth counter 0.
    r[PSW] = r[PSW] & ~0x3FFF | 2 << 10 | 1 << 9 | 1 << 7
    r[ICR] &= ~IE
    if tin is None:
        r[ICR] = r[ICR] & ~0xFF | priority
    else:
        r[D15] = tin
    r[A11] = r[PC]
    r[PC] = handler
    machine.set_registers(r)


def interrupt_program(machine, symbols, addresses, rng, own_stack):
    """Run the program with an interrupt at each address. Return their number."""
    machine.set_breakpoint(symbols["main"])
    machine.command("c")
    r = machine.registers()
    if r[PC] != symbols["main"]:
        raise Failure(f"stopped at {r[PC]:#x} before main")
    r[ICR] = r[ICR] & ~0xFF | IE
    r[BTV] = symbols["trap_table"]
    if own_stack:
        r[PSW] &= ~(1 << 9)
        r[ISP] = symbols["__stack_end"] - 0x100000
    machine.set_registers(r)
    machine.set_breakpoint(symbols["main"], False)

    syscall_vector = symbols["trap_table"] + 6 * 32
    waiting = set(addresses) - {syscall_vector}
    ends = {symbols["_Exit_d2"], symbols["unexpected_trap"]}
    for address in waiting | ends | {syscall_vector}:
        machine.set_breakpoint(address)
    active = []  # (registers, handler), the newest last
    entries = traps = tins = depth = works = 0
    while True:
        machine.command("c")
        r = machine.registers()
        pc = r[PC]
        if pc == symbols["_Exit_d2"]:
            break
        if pc == symbols["unexpected_trap"]:
            raise Failure(f"trap with TIN {r[D15]} at {r[A11]:#x}")
        if pc == syscall_vector:
            # QEMU 10.2.1 leaves ICR.IE set here. The hardware clears it.
            r[ICR] &= ~IE
            machine.set_registers(r)
            step_over(machine, pc)
            continue
        if active and pc == active[-1][0][PC] and r[PCXI] == active[-1][0][PCXI]:
            before, handler = active.pop()
            wrong = [i for i in range(len(r)) if r[i] != before[i]]
            if wrong:
                changes = " ".join(f"{i}:{before[i]:#x}->{r[i]:#x}" for i in wrong)
                raise Failure(f"{handler} at {pc:#x} changed registers {changes}")
            machine.set_breakpoint(pc, False)
            continue
        if pc not in waiting or not r[ICR] & IE:
            # Another visit, or interrupts are disabled: go on.
            # The step can end at the same address: RFE can return to an RFE.
            step_over(machine, pc)
            continue
        waiting.remove(pc)
        # The other program is not reentrant.
        kinds = ["leaf"] if active or works == MAX_WORK else ["leaf", "full", "full"]
        handler = rng.choice(kinds) + rng.choice(["_vector", "_save", "_nest", "_trap"])
        current = r[ICR] & 0xFF
        tin = None
        if handler.endswith(("_trap", "_vector")):
            tin = rng.randrange(256)
            traps, tins = traps + 1, tins + tin
        works += handler.startswith("full")
        entries += 1
        active.append((r, handler))
        depth = max(depth, len(active))
        priority = rng.randint(current + 1, 255) if current < 255 else None
        if priority is None:
            raise Failure("interrupts are enabled at the highest priority")
        if handler.startswith("full"):
            priority = rng.randint(1, 49)
        enter(machine, r, symbols[handler], priority, tin)
    if r[2]:
        raise Failure(f"wrong result in case {r[2] - 1}")
    value = {
        n: machine.read(symbols[n]) for n in ("entries", "traps", "tins", "errors")
    }
    syscalls = value["traps"] - traps
    if active or value["errors"]:
        raise Failure(f"{len(active)} unfinished handlers, {value['errors']} errors")
    if value["entries"] != entries + syscalls or not syscalls:
        raise Failure(f"{value['entries']} entries, expected {entries} + {syscalls}")
    if value["tins"] != tins + 5 * syscalls:
        raise Failure("wrong trap identification number")
    return entries, syscalls, depth


def check(job):
    """Return (entries, system calls, depth, message)."""
    seed, level, o = job
    d = os.path.join(o.work, f"{seed}{level}")
    os.makedirs(d, exist_ok=True)
    path = lambda name: os.path.join(d, name)
    rng = random.Random(f"{seed}{level}")
    text = gen_program.generate(seed)
    text = SYSCALL + re.sub(r"^  mix\(", "  SYSCALL(); mix(", text, flags=re.M)
    program = write(path("test.c"), text)
    other = write(path("work.c"), gen_program.generate(seed + 1000000))
    cases = inputs(seed, 4, False)
    table = "".join("  {%du, %du, %dull},\n" % c for c in cases)
    write(path("host.c"), PROTOTYPE + CASES % ("", table) + HOST_MAIN)
    # The programs use the same names, so llvm-objcopy hides those of the second
    # one. It cannot do that in bitcode.
    tools = os.path.join(os.path.dirname(o.clang), "")
    only_work = [tools + "llvm-objcopy", "--keep-global-symbol=work"]
    host = [o.host_cc, "-O1", *CFLAGS, f"-DWORK={MAX_WORK}"]
    code, _, err = run(host + ["-c", "-Dtest=work", other, "-o", path("work.h.o")])
    run(only_work + [path("work.h.o")])
    code, _, err2 = run(
        host + [program, path("host.c"), path("work.h.o"), "-o", path("host")]
    )
    if code:
        return 0, 0, 0, f"host compiler: {(err + err2)[:300]}"
    code, out, _ = run([path("host")])
    want = out.split()
    if code or len(want) != len(cases) + MAX_WORK:
        return 0, 0, 0, f"host program: exit {code}"
    table = "".join(
        "  {%du, %du, %dull, %su},\n" % (*c, w) for c, w in zip(cases, want)
    )
    main = write(
        path("main.c"), PROTOTYPE + CASES % ("unsigned want;", table) + TARGET_MAIN
    )
    values = ",".join(w + "u" for w in want[len(cases) :])
    handlers = write(path("handlers.c"), HANDLERS.replace("WANT", values))
    syscall = rng.choice(["leaf_trap", "leaf_vector"])
    target = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}", level]
    target += [*CFLAGS, *BARE, f'-DSYSCALL_HANDLER="{syscall}"', *o.cflags.split()]
    code, _, err = run(
        target + ["-c", "-fno-lto", "-Dtest=work", other, "-o", path("work.o")]
    )
    run(only_work + [path("work.o")])
    files = [program, main, handlers, write(path("runtime.c"), RUNTIME)]
    files += [path("work.o"), os.path.join(HERE, "crt0.S"), "-lclang_rt.builtins"]
    link = ["-T", os.path.join(HERE, "qemu.ld"), "-o", path("test.elf")]
    code, _, err2 = run(target + files + link)
    if code:
        return 0, 0, 0, f"clang: {(err + err2)[:600]}"

    out = run([tools + "llvm-objdump", "-d", "--no-show-raw-insn", path("test.elf")])[1]
    symbols = {}
    for line in run([tools + "llvm-nm", path("test.elf")])[1].splitlines():
        address, _, name = line.split()[-3:]
        symbols[name] = int(address, 16)
    # The startup code ends with the trap vectors.
    first = symbols["trap_vectors"] + 8 * 32
    addresses = [int(a, 16) for a in re.findall(r"^ *([0-9a-f]+):\s", out, re.M)]
    addresses = [a for a in addresses if a >= first]
    chosen = rng.sample(addresses, min(o.stops, len(addresses)))
    machine = Machine(
        o.qemu, path("test.elf"), os.path.join(o.sockets, f"{seed}{level}")
    )
    try:
        result = interrupt_program(machine, symbols, chosen, rng, seed % 2)
    except (Failure, OSError) as e:
        return 0, 0, 0, f"{e or type(e).__name__}"
    finally:
        machine.close()
    shutil.rmtree(d)
    return *result, None


def main():
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("--clang", required=True, help="Clang in a folder with LLVM tools")
    p.add_argument("--host-cc", default="cc")
    p.add_argument("--qemu", default="qemu-system-tricore")
    p.add_argument("--mcpu", default="tc375")
    p.add_argument("--seeds", default="0:20", metavar="FIRST:LAST")
    p.add_argument("--stops", type=int, default=150, help="interrupts per program")
    p.add_argument("--jobs", type=int, default=max(1, os.cpu_count() // 2))
    p.add_argument("--work", default="handlers-work", help="folder for failures")
    p.add_argument("--cflags", default="", help="more options for Clang")
    o = p.parse_args()
    o.clang, o.work = os.path.abspath(o.clang), os.path.abspath(o.work)
    first, last = map(int, o.seeds.split(":"))
    work = [(seed, level, o) for seed in range(first, last) for level in LEVELS]
    total, syscalls, depth, failures = 0, 0, 0, 0
    with tempfile.TemporaryDirectory() as o.sockets:
        with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
            for (seed, level, _), r in zip(work, pool.map(check, work)):
                total, syscalls = total + r[0], syscalls + r[1]
                depth = max(depth, r[2])
                if r[3]:
                    failures += 1
                    print(f"{seed} {level}: {r[3]}", flush=True)
    print(
        f"programs {len(work)}, interrupts and traps {total}, system calls {syscalls}"
    )
    print(f"deepest nesting {depth}, failures {failures}")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
