# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Run a program on tricore-sim, the simulator of the project tricore-rs.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Execution tests".
"""

import json
import re
import socket
import struct
import subprocess

# Simulated time. The CPU waits at the end, so a program that ends costs nothing.
TIME_LIMIT = "20s"


def run(simulator, elf, timeout=60):
    """Return the exit code of the program, or a text if it did not end."""
    command = [simulator, "run", elf, "--time", TIME_LIMIT, "--json"]
    try:
        p = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return "timeout"
    try:
        report = json.loads(p.stdout)
    except ValueError:
        return f"simulator: exit {p.returncode} {p.stderr.strip()[:300]}"
    place = report["cores"][0]["pc"]
    end = re.search(r"<exit_table(?:\+0x([0-9a-f]+))?>", place)
    if p.returncode or not end:
        return f"simulator: {report['stop']} at {place} {p.stderr.strip()[:300]}"
    return int(end[1] or "0", 16) // 8


class Failure(Exception):
    pass


class Machine:
    """A program under the GDB server of the simulator, stopped at its start."""

    # Registers after D0 to D15 and A0 to A15.
    LCX, FCX, PCXI, PSW, PC, ICR, ISP, BTV, BIV = range(32, 41)

    def __init__(self, simulator, elf):
        command = [simulator, "gdb", elf, "--port", "0"]
        self.process = subprocess.Popen(
            command,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        line = self.process.stdout.readline()
        port = re.search(r"127\.0\.0\.1:(\d+)", line)
        if not port:
            self.process.kill()
            raise Failure(f"simulator: {line}")
        self.socket = socket.create_connection(("127.0.0.1", int(port[1])), 30)
        self.socket.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.data = b""
        self.breakpoints = set()
        self.stepped = False
        self.command("qSupported:swbreak+")

    def close(self):
        self.socket.close()
        self.process.kill()
        self.process.wait()
        self.process.stdout.close()

    def command(self, text):
        data = text.encode()
        self.socket.sendall(b"$%s#%02x" % (data, sum(data) & 255))
        console = ""
        while True:
            while not (m := re.search(rb"\$([^#]*)#..", self.data, re.S)):
                more = self.socket.recv(65536)
                if not more:
                    raise Failure("the simulator ended")
                self.data += more
            self.data = self.data[m.end() :]
            self.socket.sendall(b"+")
            reply = m[1].decode("latin1")
            if re.fullmatch(r"O([0-9a-f]{2})+", reply):  # text for the user
                console += bytes.fromhex(reply[1:]).decode()
                continue
            if reply.startswith("T06"):
                raise Failure(console.strip())
            if re.match(r"E[0-9a-f]{2}$|E\.", reply):
                raise Failure(f"{text[:20]}: {reply}")
            return reply

    def registers(self):
        # A register without a model reads as x.
        data = bytes.fromhex(self.command("g").replace("x", "0"))
        return list(struct.unpack(f"<{len(data) // 4}I", data))

    def set_registers(self, values):
        """Write D0 to BTV. The others keep their values."""
        values = values[: self.BTV + 1]
        for i, value in enumerate(values):
            self.command(f"P{i:x}=" + struct.pack("<I", value).hex())

    def read(self, address):
        return int.from_bytes(bytes.fromhex(self.command(f"m{address:x},4")), "little")

    def resume(self):
        """Run to the next breakpoint and return the registers.

        The simulator goes on from a breakpoint at the present PC. That is wrong
        after a step that ended there, so such a breakpoint counts at once."""
        stepped, self.stepped = self.stepped, False
        if not stepped or self.registers()[self.PC] not in self.breakpoints:
            self.command("c")
        return self.registers()

    def step(self):
        self.command("s")
        self.stepped = True

    def set_breakpoint(self, address, enable=True):
        (self.breakpoints.add if enable else self.breakpoints.discard)(address)
        self.command(f"{'Z' if enable else 'z'}0,{address:x},2")
