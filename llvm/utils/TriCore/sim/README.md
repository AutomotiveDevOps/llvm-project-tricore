# TriCore tests on tricore-sim

These scripts run compiled programs on CPU0 of a simulated TC375. The simulator
is `tricore-sim` of the project tricore-rs. The scripts also need Clang with the
TriCore target, LLD and the compiler-rt builtins for TriCore.

```
$ cargo build --release -p tricore-cli        # in tricore-rs
```

| File | Purpose |
|---|---|
| `crt0.S`, `tc375.ld` | Startup code and memory map. |
| `simulator.py` | Starts the simulator and reads the exit code, or controls it through its GDB server. |
| `run_differential.py` | Random C programs, compared with the host and, with `--gcc`, a TriCore GCC. `--float` tests the FPU, and `--loops` tests loops over arrays. |
| `check_dsp_builtins.py` | The DSP builtins, compared with the operation text of the architecture manual. |
| `check_division.py` | Division of 64-bit integers in the runtime library, compared with Python. |
| `check_handlers.py` | Interrupt and trap handlers. Random programs get interrupts from the interrupt router at random instructions, and they contain SYSCALL. |
| `gen_program.py`, `gen_float_program.py`, `gen_loop_program.py` | Print the program of one seed. |

```
$ export PATH=$PATH:/path/to/tricore-rs/target/release
$ ./run_differential.py --clang build/bin/clang --seeds 0:1000
$ ./run_differential.py --clang build/bin/clang --seeds 0:1000 --float
$ ./run_differential.py --clang build/bin/clang --seeds 0:1000 --loops
$ ./check_dsp_builtins.py --clang build/bin/clang --manual volume2.txt
$ ./check_division.py --clang build/bin/clang
$ ./check_handlers.py --clang build/bin/clang --seeds 0:20
```

A program of your own:

```
$ clang --target=tricore-none-eabi -mcpu=tc375 -ffreestanding -nostartfiles \
    -nostdlib -T tc375.ld crt0.S test.c -lclang_rt.builtins -o test.elf
$ tricore-sim run test.elf
```

A microcontroller has no exit code. The program ends in WAIT at the symbol
`exit_table` + 8 * code + 4, and the report of the simulator shows this address.
The code is the result of `main()`, or 128 + 16 * class + TIN after a trap.
A program can define its own `__trap_vectors` and `__interrupt_vectors`.

## What the results mean

The simulator is not the specification, and it was never compared with hardware.
Explain each mismatch with the manual before you change the compiler.

- It stops when a program uses an undefined result or a register without a
  model. GCC 11.3.0 does that: for `(short)(x >> n)` it uses EXTR.U with a
  variable position, and the result is undefined if position + width > 32.
  `run_differential.py` counts these programs apart. For Clang it is a failure.
- The result of `qseed.f` is checked for special values only.
- The programs do not cover several CPUs, caches, memory protection or timing.
