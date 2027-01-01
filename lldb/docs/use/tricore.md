# Using LLDB On TriCore

LLDB debugs bare-metal TriCore TC1.6.2 programs over the GDB remote protocol. It
needs a GDB stub, which can be a debug probe server, an emulator or a simulator.

```
$ lldb program.elf
(lldb) gdb-remote localhost:1234
(lldb) breakpoint set --name main
(lldb) continue
(lldb) thread backtrace
```

## Backtraces

A call, an interrupt and a trap save registers in a context save area (CSA), not
on the stack. LLDB follows the list of areas from `pcxi`, so backtraces need no
debug information and work in every instruction of a function.

- After a call, the caller's D8 to D15 and A10 to A15 are known. Its D0 to D7 and
  A2 to A7 are not, and LLDB shows them as unavailable.
- An interrupt or trap handler is followed by the code that it interrupted. The
  lower registers of that code are known if the handler saved them with `svlcx`
  or `bisr`.
- The backtrace ends at the first area of the list. It also ends if the list is
  damaged and points back to itself within a few steps.

`.debug_frame` gives only the frame address (CFA). It does not describe the
registers in the context save areas.

## Registers

The stub should describe its registers in `target.xml`, with the names `d0` to
`d15`, `a0` to `a15`, `pcxi`, `psw` and `pc`. Without a description, LLDB expects
this order: `d0` to `d15`, `a0` to `a15`, `lcx`, `fcx`, `pcxi`, `psw`, `pc`,
`icr`, `isp`, `btv`, `biv`, `syscon`. This is the order of the stubs of
tricore-sim and QEMU.

## Simulator

`tricore-sim` of the project tricore-rs simulates AURIX TC3xx devices and has a
GDB server:

```
$ tricore-sim gdb program.elf --port 1234
```

Then connect with `gdb-remote 127.0.0.1:1234`. Each CPU is a thread. The program
does not exit, because a microcontroller runs on.

## Limits

- An expression cannot call a function in the program. A return needs a context
  that only a call instruction saves. Other expressions work.
- The value of a structure of more than 8 bytes is not shown after `finish`.
- `fcall` saves no context. In a function called with it, the backtrace shows the
  caller with the wrong registers and leaves out the function before the caller.
  The compiler does not use `fcall`.
- LLDB does not unwind C++ exceptions, because the target has none.

## Python

Scripting needs SWIG and the Python development files when LLDB is built:

```
$ cmake -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DLLVM_ENABLE_PROJECTS="clang;lld;lldb" -DLLVM_TARGETS_TO_BUILD= \
    -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=TriCore \
    -DLLDB_ENABLE_PYTHON=ON ../llvm
```

`lldb -P` prints the directory of the `lldb` module.
