#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Interrupt random C programs on tricore-sim with compiled handlers.

This script stops the program at random instructions through the GDB port and
requests an interrupt from the interrupt router. The simulated CPU then takes the
interrupt as soon as ICR.IE and ICR.CCPN permit it, so only a handler that starts
with BISR is interrupted itself. The program also contains SYSCALL instructions
for each kind of trap handler. Many handlers run another random program.

When an interrupt handler returns, all registers and the list of free contexts
must be as before. At the end, the results of both programs must be right.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Interrupt and trap
handlers"; TC-ABI-013, TC-HW-006.
"""

import argparse
import concurrent.futures
import itertools
import os
import random
import re
import shutil
import sys

import gen_program
from run_differential import BARE, CASES, CFLAGS, HERE, PROTOTYPE, RUNTIME
from run_differential import TARGET_MAIN, inputs, run, write
from simulator import Failure, Machine

LEVELS = ["-O0", "-O1", "-O2", "-Os"]
MAX_WORK = 150  # handlers that run the other program
PC, PCXI, ICR, PSW, ISP = (
    Machine.PC,
    Machine.PCXI,
    Machine.ICR,
    Machine.PSW,
    Machine.ISP,
)
A11, A15, D15 = 16 + 11, 16 + 15, 15
IE = 1 << 15

# A software request of the interrupt router for CPU0: SRE and SETR.
SRC_GPSR00 = 0xF0038990
REQUEST = 1 << 26 | 1 << 10

# The handler of priority n is INTERRUPTS[n % 6]. The handlers with BISR set the
# priority 50 or 200, so each one only gets priorities below that.
INTERRUPTS = ["leaf_vector", "leaf_save", "leaf_nest"]
INTERRUPTS += ["full_vector", "full_save", "full_nest"]
PRIORITIES = {
    name: [
        n
        for n in range(6, 255)
        if n % 6 == i and n < (50 if name[:4] == "full" else 200 if i == 2 else 255)
    ]
    for i, name in enumerate(INTERRUPTS)
}
TRAPS = ["leaf_trap", "full_trap", "leaf_vector_trap", "full_vector_trap"]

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
static inline __attribute__((always_inline)) void full(void) {
  unsigned i = works;
  if (i == sizeof want / sizeof *want) {
    leaf();
    return;
  }
  works = i + 1;
  __atomic_fetch_add(&entries, 1, __ATOMIC_RELAXED);
  if (work(i * 77777u, ~i, i * 0x123456789abull) != want[i]) errors++;
}
/* The code at the vector of an interrupt gives 256 for the TIN. */
static inline __attribute__((always_inline)) void count(unsigned tin) {
  if (tin != 256) traps++, tins += tin;
}

#define VECTOR __attribute__((interrupt_handler))
#define SAVE __attribute__((tricore_interrupt))
#define NEST(n) __attribute__((tricore_interrupt(n)))
#define TRAP __attribute__((tricore_trap))
VECTOR void full_vector(unsigned tin) { count(tin); full(); }
VECTOR void leaf_vector(unsigned tin) { count(tin); leaf(); }
SAVE void full_save(void) { full(); }
SAVE void leaf_save(void) { leaf(); }
NEST(50) void full_nest(void) { full(); }
NEST(200) void leaf_nest(void) { leaf(); }
TRAP void full_trap(unsigned tin) { count(tin); full(); }
TRAP void leaf_trap(unsigned tin) { count(tin); leaf(); }

#define JUMP(name) "movh.a %a14, hi:" name "\\n lea %a14, [%a14]lo:" name \\
  "\\n ji %a14\\n"
#define ALONE(name) ".p2align 5\\n" JUMP(name)
/* The code at the vector of iLLD. */
#define SAVED(name) ".p2align 5\\n svlcx\\n mov %d4, 256\\n" JUMP(name)
__asm__(".text\\n.p2align 13\\n.globl __interrupt_vectors\\n__interrupt_vectors:\\n"
        ".rept 43\\n"
        SAVED("leaf_vector") ALONE("leaf_save") ALONE("leaf_nest")
        SAVED("full_vector") ALONE("full_save") ALONE("full_nest")
        ".endr\\n");

/* SYSCALL n takes entry n. */
__asm__(".p2align 8\\n.globl __trap_vectors\\n__trap_vectors:\\n"
        ".rept 6\\n.p2align 5\\n j unexpected_trap\\n.endr\\n"
        ".p2align 5\\n"
        "movh.a %a14, hi:trap_entries\\n lea %a14, [%a14]lo:trap_entries\\n"
        "addsc.a %a14, %a14, %d15, 2\\n ld.a %a14, [%a14]\\n ji %a14\\n"
        ".p2align 5\\n.globl unexpected_trap\\nunexpected_trap: j unexpected_trap\\n"
        "leaf_vector_trap:\\n svlcx\\n mov %d4, %d15\\n" JUMP("leaf_vector")
        "full_vector_trap:\\n svlcx\\n mov %d4, %d15\\n" JUMP("full_vector")
        ".globl request_interrupt\\n"
        "request_interrupt: st.w [%a15], %d15\\n nop\\n"
        ".section .rodata\\n.p2align 2\\n"
        "trap_entries: .word leaf_trap, full_trap, leaf_vector_trap, full_vector_trap\\n"
        ".text\\n");
"""
SYSCALL = """
#ifdef __tricore__
#define SYSCALL(n) __asm__ volatile("syscall %0" : : "i"(n))
#else
#define SYSCALL(n) (void)0
#endif
"""


def visible(registers):
    """The registers that a handler must preserve."""
    r = list(registers)
    r[ICR] &= IE | 0xFF  # without the pending priority
    return r[: Machine.BIV + 1]


def request(machine, before, priority, symbols):
    """Request an interrupt and return the registers that it found.

    The CPU itself writes to the interrupt router, with interrupts disabled, and
    gets its registers back. It may execute some instructions before it takes the
    interrupt."""
    r = list(before)
    r[PC], r[A15], r[D15] = symbols["request_interrupt"], SRC_GPSR00, REQUEST | priority
    r[ICR] &= ~IE
    machine.set_registers(r)
    machine.step()
    machine.set_registers(before)
    for _ in range(8):
        before = machine.registers()
        machine.step()
        after = machine.registers()
        if after[ICR] & 0xFF == priority and not after[ICR] & IE:
            if after[A11] != before[PC]:
                raise Failure(
                    f"interrupt at {before[PC]:#x} returns to {after[A11]:#x}"
                )
            return before
    raise Failure(f"no interrupt of priority {priority} at {before[PC]:#x}")


def step_over(machine, address):
    machine.set_breakpoint(address, False)
    machine.step()
    machine.set_breakpoint(address)


def choose(rng, active, works, current):
    """Return a handler and a priority above the current one, or None."""
    # The other program is not reentrant.
    names = INTERRUPTS[:3]
    if not active and works < MAX_WORK:
        names = names + INTERRUPTS[3:] * 2
    rng.shuffle(names)
    for name in names:
        if possible := [n for n in PRIORITIES[name] if n > current]:
            return name, rng.choice(possible)
    return None


# The program and nested handlers share 200 KB. Their large arrays are limited so
# that they fit: 48 KB for the program, and 38 KB for each handler.
PROGRAM_STACK = 0x10000


def interrupt_program(machine, symbols, addresses, rng, own_stack):
    """Run the program with an interrupt at each address. Return their number."""
    machine.set_breakpoint(symbols["main"])
    r = machine.resume()
    if r[PC] != symbols["main"]:
        raise Failure(f"stopped at {r[PC]:#x} before main")
    r[ICR] = r[ICR] & ~0xFF | IE
    if own_stack:
        r[PSW] &= ~(1 << 9)
        r[ISP] = symbols["__stack_end"] - PROGRAM_STACK
    machine.set_registers(r)
    machine.set_breakpoint(symbols["main"], False)

    waiting = set(addresses)
    for address in waiting | {symbols["_Exit_d2"], symbols["unexpected_trap"]}:
        machine.set_breakpoint(address)
    active = []  # (registers, handler), the newest last
    entries = depth = 0
    while True:
        r = machine.resume()
        pc = r[PC]
        if pc == symbols["_Exit_d2"]:
            break
        if pc == symbols["unexpected_trap"]:
            raise Failure(f"trap with TIN {r[D15]} at {r[A11]:#x}")
        returned = False
        while active and (pc, r[PCXI]) == (active[-1][0][PC], active[-1][0][PCXI]):
            before, handler = active.pop()
            returned = True
            now, then = visible(r), visible(before)
            if now != then:
                changes = " ".join(
                    f"{i}:{a:#x}->{b:#x}"
                    for i, (a, b) in enumerate(zip(then, now))
                    if a != b
                )
                raise Failure(f"{handler} at {pc:#x} changed registers {changes}")
        if returned:
            if pc not in waiting and all(pc != a[0][PC] for a in active):
                machine.set_breakpoint(pc, False)
            else:
                step_over(machine, pc)
            continue
        choice = None
        if pc in waiting and r[ICR] & IE:
            choice = choose(rng, active, machine.read(symbols["works"]), r[ICR] & 0xFF)
        if not choice:
            # Another visit, or interrupts are disabled: go on. The step can end
            # at the same address: RFE can return to an RFE.
            step_over(machine, pc)
            continue
        waiting.remove(pc)
        handler, priority = choice
        machine.set_breakpoint(pc, False)
        before = request(machine, r, priority, symbols)
        entries += 1
        active.append((before, handler))
        depth = max(depth, len(active))
        for address in {pc, before[PC]}:
            if address == before[PC] or any(address == a[0][PC] for a in active):
                machine.set_breakpoint(address)
    if r[2]:
        raise Failure(f"wrong result in case {r[2] - 1}")
    value = {
        n: machine.read(symbols[n]) for n in ("entries", "traps", "tins", "errors")
    }
    if active or value["errors"]:
        raise Failure(f"{len(active)} unfinished handlers, {value['errors']} errors")
    if value["entries"] != entries + value["traps"] or not value["traps"]:
        raise Failure(
            f"{value['entries']} entries, {entries} interrupts, {value['traps']} traps"
        )
    return entries, value["traps"], depth


def check(job):
    """Return (interrupts, traps, depth, message)."""
    seed, level, o = job
    d = os.path.join(o.work, f"{seed}{level}")
    os.makedirs(d, exist_ok=True)
    path = lambda name: os.path.join(d, name)
    rng = random.Random(f"{seed}{level}")
    text = gen_program.generate(seed, words=12000)
    kinds = itertools.cycle(range(len(TRAPS)))
    text = SYSCALL + re.sub(
        r"^  mix\(", lambda _: f"  SYSCALL({next(kinds)}); mix(", text, flags=re.M
    )
    program = write(path("test.c"), text)
    other = write(path("work.c"), gen_program.generate(seed + 1000000, words=9400))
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
    target = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}", level]
    target += [*CFLAGS, *BARE, *o.cflags.split()]
    code, _, err = run(
        target + ["-c", "-fno-lto", "-Dtest=work", other, "-o", path("work.o")]
    )
    run(only_work + [path("work.o")])
    files = [program, main, handlers, write(path("runtime.c"), RUNTIME)]
    files += [path("work.o"), os.path.join(HERE, "crt0.S"), "-lclang_rt.builtins"]
    link = ["-T", os.path.join(HERE, "tc375.ld"), "-o", path("test.elf")]
    code, _, err2 = run(target + files + link)
    if code:
        return 0, 0, 0, f"clang: {(err + err2)[:600]}"

    out = run([tools + "llvm-objdump", "-d", "--no-show-raw-insn", path("test.elf")])[1]
    symbols = {}
    for line in run([tools + "llvm-nm", path("test.elf")])[1].splitlines():
        address, _, name = line.split()[-3:]
        symbols[name] = int(address, 16)
    first = symbols["startup_end"]
    addresses = [int(a, 16) for a in re.findall(r"^ *([0-9a-f]+):\s", out, re.M)]
    special = ("request_interrupt", "unexpected_trap")
    addresses = [
        a for a in addresses if a >= first and a not in [symbols[n] for n in special]
    ]
    chosen = rng.sample(addresses, min(o.stops, len(addresses)))
    machine = Machine(o.simulator, path("test.elf"))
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
    p.add_argument("--simulator", default="tricore-sim", help="of tricore-rs")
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
    total, traps, depth, failures = 0, 0, 0, 0
    with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
        for (seed, level, _), r in zip(work, pool.map(check, work)):
            total, traps = total + r[0], traps + r[1]
            depth = max(depth, r[2])
            if r[3]:
                failures += 1
                print(f"{seed} {level}: {r[3]}", flush=True)
    print(f"programs {len(work)}, interrupts {total}, traps {traps}")
    print(f"deepest nesting {depth}, failures {failures}")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
