# TriCore tests on QEMU

These scripts run compiled programs on the `tricore_testboard` machine of
`qemu-system-tricore`. They need Clang with the TriCore target, LLD and the
compiler-rt builtins for TriCore.

| File | Purpose |
|---|---|
| `crt0.S`, `qemu.ld` | Startup code and memory map. The exit code of QEMU is the result of `main()`. |
| `run_differential.py` | Random C programs, compared with the host and, with `--gcc`, a TriCore GCC. `--float` tests the FPU. |
| `check_dsp_builtins.py` | The DSP builtins, compared with the operation text of the architecture manual. |
| `gen_program.py`, `gen_float_program.py` | Print the program of one seed. |

```
$ ./run_differential.py --clang build/bin/clang --seeds 0:1000
$ ./run_differential.py --clang build/bin/clang --seeds 0:1000 --float
$ ./check_dsp_builtins.py --clang build/bin/clang --manual volume2.txt
```

A program of your own:

```
$ clang --target=tricore-none-eabi -mcpu=tc162p -ffreestanding -nostartfiles \
    -nostdlib -T qemu.ld crt0.S test.c -lclang_rt.builtins -o test.elf
$ qemu-system-tricore -M tricore_testboard -cpu tc37x -display none \
    -kernel test.elf; echo $?
```

An exit code of 128 or more is a trap: 128 + 16 * class + TIN.

## What the results mean

QEMU is not the specification. Explain each mismatch with the manual before you
change the compiler. The programs do not cover interrupts, several cores,
caches, memory protection or timing. QEMU 10.2.1 does not implement `cachei.i`,
`ftoq31`, `ftoq31z`, `q31tof` and `wait`, and it does not trap on an access to an
unmapped address.
