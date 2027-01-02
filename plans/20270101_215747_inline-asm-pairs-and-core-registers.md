# 64-bit operands of inline assembly and names of core registers

iLLD and the FreeRTOS and ChibiOS ports of tricore-rs are written for GCC. Clang rejects two things in them: 64-bit operands with the constraint `d`, and core registers by name, such as `$pcxi`. This plan adds both, so that the firmware examples build from unmodified source.

## Operands

A 64-bit value with the constraint `d` or `r` is in a pair of data registers, E0 to E14. The code generator has one operand for the pair, so that the register allocator sees both halves, and early-clobber and tied operands work.

Operand modifiers, found with GCC 13.4.1 as a black box:

| Modifier | 64-bit operand in E4 | 32-bit operand in D4 | Immediate |
|---|---|---|---|
| none | `%d4` | `%d4` | value |
| `A` | `%e4` | error | error |
| `L` | `%d4` | `%d4` | lower 32 bits |
| `H` | `%d5` | error | upper 32 bits |

GCC prints the next register for `A` and `H` with a 32-bit operand. That register belongs to another value, so Clang reports an error.

## Core registers

The assembler accepts `$name` as the address in MFCR and MTCR, in upper or lower case, as GNU as does. The names and addresses come from volume 1, Table 21, and from the register header of iLLD. Each one is compared with GNU as. A name for which the sources have different addresses is left out, because a wrong address changes another register without a message. The number always works.

## Questions and assumed answers

The request was "Add them", so these answers are assumptions.

| Question | Answer |
|---|---|
| Does plain `%0` print the pair or the lower register? | The lower register, as in GCC. iLLD relies on it. |
| What about 64-bit values in address registers (`a`)? | Still an error. iLLD has none, and pointers have 32 bits. |
| What about `double`, and structures of 8 bytes? | They are supported like `long long`. |
| What about more than 64 bits? | Still an error. |
| What about a register variable, `asm("d6")`, for a 64-bit value? | It means E6. An odd register is an error. |
| What about a register variable, `asm("e6")`, for a 32-bit value? | An error. |
| Does a clobber of `e4` or `p4` work? | It had no effect, which the tests of this plan found. It now covers both registers. |
| Is `$pcxi` possible in other instructions or in `.word`? | No. Only MFCR and MTCR take such an address. |
| Is `pcxi` without `$` a register? | No. It could be a symbol of the program. |
| What does an unknown `$name` do? | It is an error. GNU as makes an undefined symbol of it. |
| Does the compiler print names in its own output? | No. It prints numbers, as before, so that each assembler accepts them. |
| Which cores? | The names of TC1.6.2, the only core that LLVM supports. |
| Are the constraints of GCC for other registers included? | No. iLLD does not use them. |

## TODO

- [x] Save and commit this plan
- [x] 64-bit operands and their modifiers, with tests
- [x] Names of core registers, with tests
- [x] Documentation
- [x] Compiler tests, execution tests, and firmware examples from unmodified source

## Results

All examples of tricore-rs for TC334 and TC375 build from unmodified source, with FreeRTOS, ChibiOS and Trampoline. iLLD casts an output of inline assembly, which needs the option `-Wno-invalid-gnu-asm-cast`.

On tricore-sim, 79 of 80 checks pass, the same number as with GCC 13.4.1. The other one is Stack_Monitor_TC334, which also fails with GCC 13.4.1. It expects the stack frames of GCC 11.3.1. Clang keeps only the element of a local array that the program uses, so the recursion needs more calls for the same stack, and the call depth counter overflows.

The instruction counts of the three examples in `20270101_214109_tricore-firmware-fixes.md` did not change.

Execution tests without a failure: 150 integer programs, 100 float programs, 48 handler programs and 240 DSP builtins.
