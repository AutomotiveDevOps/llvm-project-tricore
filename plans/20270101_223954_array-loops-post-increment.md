# Array loops with post-increment addressing

In loops over arrays, GCC 13.4.1 loads a value and advances the pointer in one instruction, such as `ld.h %d4, [%a3+]2`. LLVM computes each address again. In a benchmark of ten small programs, LLVM needs 94 % more instructions than GCC for a FIR filter at -O2, and 109 % more for a matrix product at -O3.

## Causes

- The code generator never selects the post-increment forms of the loads and stores.
- LLVM has no cost model for TriCore. Loop strength reduction does not know that the increment is free, and prefers one shared index to one pointer per array.
- Full unrolling at -O3 makes one pointer per row of the matrix. These are more pointers than there are address registers, so most of them are spilled to the stack.

## Fixes

Selection: loads and stores of 8, 16 and 32 bits have a legal post-increment form. The step is a constant of 10 bits with a sign. The updated pointer is in the same address register as the base.

Cost model: a new `TriCoreTargetTransformInfo` tells the optimizer to prefer post-increment addressing, and how many registers there are. Unrolling is limited if measurements show that the cost model alone does not prevent the spills.

Address registers: no change was needed. The pass that selects address registers already treats the updated pointer as an address.

Elements at a constant distance: in `a[i][3] + a[i][9]`, each access had its own symbol address, `a+12` and `a+36`. The offset moves from the symbol to the access, so that all elements share one address. ADDSC.A takes the address as its base, which saves two copies between register files.

Loop counters: a late pass joins a decrement or increment by one and the following conditional jump to JNED or JNEI.

## Questions and assumed answers

The request was "Fix the array loops", so these answers are assumptions.

| Question | Answer |
|---|---|
| Are volatile accesses included? | Yes. The access keeps its width and count. Only the address update moves. |
| Is pre-increment (`[+%a2]4`) included? | No. Loops in C seldom need it. |
| Are 64-bit accesses (`ld.d`) included? | No. LLVM splits 64-bit values before selection. |
| What if the step does not fit into 10 bits? | The pointer is advanced by a separate instruction, as now. |
| What about a step that is a variable? | The same. There is no such instruction. |
| What about circular and bit-reverse addressing? | Not included. They need intrinsics. |
| What about the hardware `loop` instruction? | Not included. It is a separate change with its own requirement, TC-CG-015. |
| May code size grow? | Only at -O3. At -Os the size of the examples must not grow noticeably. |
| Is -O3 unrolling turned off? | No. It is limited only where it makes code slower. |
| May other programs become slower? | No benchmark and no example may need noticeably more instructions than before. Exceptions are reported. |
| Does this fix quicksort and 64-bit division? | No. They have other causes. |
| What about unaligned data? | Unchanged. Accesses that are split today stay split. |

## TODO

- [x] Save and commit this plan
- [x] Post-increment loads and stores, with tests
- [x] Cost model for loops, with tests
- [x] Documentation
- [x] Compiler tests, execution tests, firmware examples and benchmark

## Results

Executed instructions on tricore-sim, compared with GCC 13.4.1. Less is better. The simulator has no pipeline or memory timing.

| Ten kernels, geometric mean | Before | Now |
|---|---|---|
| -O2 | -1.7 % | -22.3 % |
| -O3 | +25.6 % | -1.5 % |
| -Os | -3.6 % | -21.3 % |

| Kernel | Before | Now |
|---|---|---|
| FIR filter, -O2 | +94.1 % | +1.5 % |
| Integer matrix, -O3 | +108.9 % | -3.4 % |
| Float matrix, -O3 | +77.2 % | -2.7 % |
| Quicksort, -O2 | +19.6 % | +5.6 % |
| 64-bit division, -O2 | +49.7 % | +49.6 % |

No limit for unrolling was needed. Ten instructions of the matrix kernel at -O3 still save or restore a register on the stack.

The firmware examples gain less, because they have few array loops: 46 examples need 6.9 % fewer instructions than with GCC, and 6.4 % before. Multicore_Blink needs 6 % more than before. Its three cores share a lock, and CPU0 now arrives while another core holds it. The waiting is the whole difference.

On tricore-sim, 79 of 80 checks of the examples pass, as before. Execution tests without a failure: 600 array loop programs, 180 integer programs, 60 float programs, 144 handler programs and 240 DSP builtins. The handler test first failed for one program, because its interrupt stack was inside an array of the interrupted program. That was a fault of the test.

Still slower than GCC: 64-bit division, which is a function of the runtime library, and quicksort.
