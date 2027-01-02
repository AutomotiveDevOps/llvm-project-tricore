# TriCore Support

Clang compiles C and C++ for Infineon TriCore TC1.6.2, the core of the AURIX
TC3xx devices. The target is bare metal and uses the TriCore EABI v2.9.

```console
$ clang --target=tricore-none-eabi -mcpu=tc375 -O2 -c main.c
$ clang --target=tricore-none-eabi -mcpu=tc375 -fuse-ld=lld -nostdlib -T tc375.ld main.o -o main.elf
```

`tricore-elf`, `tricore-none-elf` and `tricore-unknown-none-eabi` are the same
target.

## Options

`-mcpu=<name>`
: The core (`tc162p`), a chip (`tc375`) or a chip family (`tc37x`).
  `--print-supported-cpus` lists the names. There is no default. Clang reports
  an error if neither `-mcpu=` nor `-march=` is present.

`-march=tc162`
: The architecture. With `-mcpu=`, both must agree. Without it, the core is
  `tc162p`.

`-mtune=<name>`
: The core to schedule for. It accepts the names of `-mcpu=` and does not change
  which instructions are available.

`-mabi=eabi`
: The only ABI, and the default.

The name of a chip selects its core and a macro. It does not select a linker
script, a memory size or a startup file. The program has to supply them.

## Macros

| Macro | Defined for |
| --- | --- |
| `__tricore__`, `__tricore`, `__TRICORE__` | Every TriCore target |
| `__TRICORE_FPU__` | The compiler uses the FPU |
| `__TC162__` | The architecture |
| `__TC162P__` | The core |
| `__TC375__`, `__TC37X__` and so on | The chip or the family in `-mcpu=` |

## Data layout

- `long long`, `double` and `long double` have 8 bytes and 4-byte alignment.
- A structure or union that is larger than one byte has at least 2-byte
  alignment.
- The width of a bit-field sets its alignment: 1 byte for up to 8 bits, 2 bytes
  for up to 16 bits and 4 bytes for more. The declared type has no effect. A
  field that would cross two 16-bit boundaries starts at the next halfword.
- In C, a bit-field whose type is written as plain `int`, `short`, `long` or
  `long long` is unsigned. A typedef name such as `int32_t` keeps its sign.
  `-fsigned-bitfields` makes plain bit-fields signed. In C++ they are always
  signed, as the language requires.
- An enumeration has the smallest size, 1, 2 or 4 bytes, that holds its values
  as a signed integer. `-fno-short-enums` makes it 4 bytes.

### Differences from GCC

GCC for TriCore differs from the EABI here. Objects from both compilers must
agree on the types that they share.

- GCC gives every enumeration 4 bytes. Use `-fno-short-enums` with Clang, or
  give the enumeration a value that needs 4 bytes. With `-fshort-enums`, GCC
  uses an unsigned size, so that an enumeration up to 200 has 1 byte in GCC and
  2 bytes in Clang.
- For a bit-field of exactly 8 or 16 bits, GCC uses the alignment of the
  declared type. `struct { int a : 8; }` has 4 bytes in GCC and 1 byte in Clang.
  Declare such a field as `char` or `short`, and both agree.
- A volatile bit-field is read and written with the width of its declared type,
  as in GCC with `-fstrict-volatile-bitfields`. Peripheral registers need this.
  `-fno-aapcs-bitfield-width` turns it off. The access is narrower if the word
  also holds a member that is not a bit-field.
- In inline assembly, the modifiers `A` and `H` of a 32-bit operand are errors.
  GCC prints the next register, which belongs to another value.
- A cast of an output of inline assembly, such as `"=d"((long long)x)`, is an
  error in Clang on every target. iLLD has one. With
  `-Wno-invalid-gnu-asm-cast`, Clang ignores the cast.
- In GCC, `int32_t` is `long`. In Clang it is `int`. This changes the names of
  C++ functions that have such a parameter.

The EABI gives enumerations a signed type. Clang uses an unsigned type of the
same size if no value is negative, so that a narrow bit-field holds all values.

## Floating point

Single precision uses the FPU. Double precision uses the runtime library.
`-msoft-float` makes single precision use the library too. Arguments are in the
same registers with and without the FPU, so both kinds of object can be linked.

The FPU differs from IEEE 754 in these points:

- Addition, subtraction, multiplication, division and multiply-add replace
  denormal operands and results by zero. Comparisons do not, so `a != b` does
  not say that `a - b` is not zero. The default is
  `-fdenormal-fp-math-f32=dynamic`, which stops the optimizer from assuming
  either behaviour.
- The optimizer can still remove or narrow an operation if the result is the
  same without denormals: `x * 1.0f` becomes `x`, and `(float)((double)x * 3.0)`
  becomes a single-precision product. A denormal `x` then gives a different
  result from the one without the optimization.
- A comparison with a quiet NaN does not set the invalid flag, also for `<`,
  `<=`, `>` and `>=`.

`madd.f` and `msub.f` round once. Clang uses them for `a * b + c` in one
expression unless `-ffp-contract=off` is given, and for `fmaf` with
`-fno-math-errno`. By default, a math function may set `errno`, so `fmaf` and
`lrintf` are calls to the C math library.

`__builtin_tricore_updfl` sets the rounding mode and the flags of the FPU. The
compiler assumes that the mode is round-to-nearest, except in code with
`-frounding-math` or `#pragma STDC FENV_ACCESS ON`. The runtime library always
rounds to nearest.

## Atomic operations

Atomic operations of 1, 2 and 4 bytes are lock-free. Loads and stores are single
instructions. The others use `cmpswap.w`, `swap.w` and `swapmsk.w` on the
aligned word that contains the object, also if the object is smaller than a
word.

| Order | Barrier |
| --- | --- |
| Relaxed | None |
| Acquire, consume | `dsync` after the operation |
| Release | `dsync` before the operation |
| Acquire and release | `dsync` before and after the operation |
| Sequentially consistent | `dsync` before and after the operation, but only after a load |
| `atomic_thread_fence` | `dsync` |
| `atomic_signal_fence` | None, it only stops the compiler |

Operations on 8 bytes call functions such as `__atomic_load`, or
`__atomic_load_8` if the object has 8-byte alignment. They are not lock-free.

`dsync` does not change the data cache, and the caches of the cores are not
coherent. Objects that several cores share, atomic or not, must be in memory
that the cores do not cache. The section and its address are up to the program.

A peripheral register can need a certain access width. Use `volatile` for it, or
`__builtin_tricore_ldmst` to change some bits of a word atomically.

## Builtins

The prototypes need no header.

| Builtin | Instruction |
| --- | --- |
| `unsigned __builtin_tricore_mfcr(unsigned address)` | `mfcr` |
| `void __builtin_tricore_mtcr(unsigned address, unsigned value)` | `mtcr` |
| `void __builtin_tricore_dsync(void)` | `dsync` |
| `void __builtin_tricore_isync(void)` | `isync` |
| `void __builtin_tricore_enable(void)` | `enable` |
| `unsigned __builtin_tricore_disable(void)` | `disable`, returns the old state |
| `void __builtin_tricore_restore(unsigned state)` | `restore` |
| `void __builtin_tricore_debug(void)` | `debug` |
| `void __builtin_tricore_nop(void)` | `nop` |
| `void __builtin_tricore_wait(void)` | `wait` |
| `void __builtin_tricore_syscall(unsigned number)` | `syscall` |
| `unsigned __builtin_tricore_crc32_b(unsigned crc, unsigned data)` | `crc32.b` |
| `unsigned __builtin_tricore_crc32b_w(unsigned crc, unsigned data)` | `crc32b.w` |
| `unsigned __builtin_tricore_crc32l_w(unsigned crc, unsigned data)` | `crc32l.w` |
| `unsigned __builtin_tricore_parity(unsigned value)` | `parity` |
| `void __builtin_tricore_updfl(unsigned value)` | `updfl`, bits 15 to 8 select the bits that bits 7 to 0 replace |
| `void __builtin_tricore_ldmst(volatile unsigned *p, unsigned value, unsigned mask)` | `ldmst` |
| `unsigned __builtin_tricore_swapmsk_w(volatile unsigned *p, unsigned value, unsigned mask)` | `swapmsk.w`, returns the old word |

`address` is a constant multiple of 4 up to `0xfffc`. `number` is a constant up
to 255. `mtcr` does not add the `isync` that the architecture requires after it.

### DSP builtins

There is a builtin for each DSP instruction on data registers that C cannot
express: packed bytes and halfwords, fractions, saturation, and the searches and
conversions that go with them. Packed values have the type `int`, with the first
element in the low bits. `clang/include/clang/Basic/BuiltinsTriCoreDSP.td` lists
all of them with their types.

The name is `__builtin_tricore_` and the mnemonic, with `_` for a dot:

- `_e` follows if the accumulator or the result has 64 bits and the instruction
  also has a 32-bit form: `madds_e`, `mul_q_e`.
- The halves of the operands follow: `mul_h_ul(a, b, n)` is `mul.h` with `b ul`,
  and `madd_q_ll(d, a, b, n)` is `madd.q` with `a l` and `b l`.
- The last argument `n` is the shift of the product, and a constant 0 or 1.

```
// Dot product of packed Q15 values. The sum has 47 fraction bits.
long long dot(const int *a, const int *b, int n) {
  long long sum = 0;
  for (int i = 0; i < n; i++)
    sum = __builtin_tricore_maddm_h_ul(sum, a[i], b[i], 1);
  return sum;
}
```

The overflow flags in PSW are not available to the program. `pack` has no
builtin, because it rounds with the carry flag.

Ordinary C also gives DSP instructions: `madd` and `msub` with a 64-bit sum for
`sum + (long long)a * b`, `extr` and `insert` for bit-fields, and `sat.b`,
`sat.h` and `adds` for the usual ways to write saturation.

## Interrupt and trap handlers

An interrupt or trap saves only the upper context. The attribute of the handler
says who saves the lower context:

| Attribute | Lower context | Parameter |
| --- | --- | --- |
| `interrupt_handler` | The code at the vector saves it, as in iLLD and GCC | None, or one integer in `d4` from the vector |
| `tricore_interrupt` | The handler starts with `svlcx` | None |
| `tricore_interrupt(N)` | The handler starts with `bisr N`, which also sets the CPU priority to `N` and enables interrupts | None |
| `tricore_trap` | The handler starts with `svlcx` | None, or the trap identification number |

Each handler returns with `rslcx` and `rfe`. It must return `void`, and a program
cannot call it directly. It stays in the object file without a reference.

Use the attribute that fits the vector. If both or neither save the lower
context, the return from the handler causes a context trap or restores the wrong
registers. The macro `IFX_INTERRUPT` of iLLD works without changes.

The attribute `interrupt` is an error. GCC gives it another convention.

The compiler does not make the vector tables. This example has one vector of each
kind. The linker script must put the sections at the addresses that `BIV` and
`BTV` select:

```c
__attribute__((tricore_interrupt)) void timer(void) { ticks++; }
__asm__(".section .intvec_10,\"ax\",@progbits\n"
        "  movh.a %a14, hi:timer\n"
        "  lea %a14, [%a14]lo:timer\n"
        "  ji %a14\n"
        ".text\n");

__attribute__((tricore_trap)) void system_call(unsigned tin) { last = tin; }
__asm__(".section .trapvec_6,\"ax\",@progbits\n"
        "  movh.a %a14, hi:system_call\n"
        "  lea %a14, [%a14]lo:system_call\n"
        "  ji %a14\n"
        ".text\n");
```

The vectors can change `a14`, because it is in the upper context.

`rfe` returns to the instruction that caused a synchronous trap, and that
instruction runs again. After `syscall` it returns to the next instruction. A
handler for the trap FCU cannot return, because no context was saved.

## Inline assembly

| Constraint | Operand |
| --- | --- |
| `d` | A data register |
| `a` | An address register |
| `Ks<w>` | A signed immediate of `w` bits |
| `Ku<w>` | An unsigned immediate of `w` bits |

The width is one digit from `1` to `9` or `a` (10) to `g` (16), as in `Ks9` and
`Kug`. A register operand has at most 32 bits.

## Runtime library

Double precision, 64-bit division and other operations without an instruction
call functions of the compiler-rt builtins. Build the library with Clang:

```
cmake -G Ninja -S llvm -B build -C clang/cmake/caches/BaremetalTriCore.cmake \
  -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_PROJECTS="clang;lld"
ninja -C build clang lld builtins-tricore-unknown-none-eabi
```

The library goes into the resource directory of Clang, and the driver links it.
With `-nostdlib`, add `-lclang_rt.builtins`. All chips use the same library.

The library rounds to nearest, and it does not report floating-point exceptions.
It also converts half precision, for `__fp16`. There is no `_Float16`.

Division of 64-bit integers uses `div.u` and `dvstep.u`. Its time depends on the
operands. A program that links libgcc instead gets the routine of GCC.

Some functions must come from elsewhere:

| Functions | Needed by | Source |
| --- | --- | --- |
| `memcpy`, `memmove`, `memset` | Copies and initialization, also in freestanding code | C library or the program |
| `sqrtf`, `fmodf` and others | The math builtins | C math library |
| `abort` | `__builtin_trap`, and overflow with `-ftrapv` | C library or the program |
| `__atomic_load_8`, `__atomic_load` and others | Atomic operations on more than 4 bytes | The program |

The atomic functions must be atomic for all cores that share the memory. The
compiler-rt file `atomic.c` is not in the library. It waits for a lock, so an
interrupt handler that needs the lock of the code that it interrupted waits
forever. The locks would also have to be in memory that no core caches.

The library has no startup code. Reset, the context save areas, the stack, the
copy of initialized data, the clearing of `.bss` and the watchdogs belong to the
program.

`llvm/utils/TriCore/check_runtime_symbols.py` accounts for every function that
the compiler can call.

## Inline assembly

The constraint `d` is a data register and `a` is an address register. A 64-bit
value with the constraint `d` or `r` is in a pair of data registers.

| Modifier | 64-bit operand in `e4` | 32-bit operand in `d4` |
| --- | --- | --- |
| None, as in `%0` | `%d4` | `%d4` |
| `%A0` | `%e4` | Error |
| `%L0` | `%d4` | `%d4` |
| `%H0` | `%d5` | Error |

`mfcr` and `mtcr` accept the name of a core register, such as `$psw` or `$PCXI`,
or its address. The assembler knows the names of volume 1, Table 21, and of
iLLD. Use the address of `PMA0`, `TR0EVT`, `TR1EVT`, and of the load and current
values of `TPS_EXTIM`, because the sources have different addresses for them.

## Section pragma

`#pragma section` places definitions as in GCC for TriCore. iLLD uses it for the
startup code, trap tables and boot headers.

| Source | Applies to |
| --- | --- |
| `#pragma section ".name" ax` or `x` | Functions |
| `#pragma section ".name" aw`, `w`, or no flags | Variables and constants, in one writable section |
| `#pragma section ".name" a` | Constants |
| `#pragma section ".name" awB` | Variables without an initial value |
| `#pragma section` | Ends the pragma that was opened last |

A pragma for code and one for data can be open at the same time. Two of the same
kind, other flags and an alignment are errors. A `section` attribute has
priority over the pragma. With `-fms-extensions`, the pragma has the meaning of
Microsoft C.

## Loops over arrays

With optimization, a load or store also advances its pointer, such as
`ld.h %d4, [%a5+]`, if the step is a constant from -512 to 511. Elements of an
array at a constant distance, such as `a[i][3]` and `a[i][9]`, share one address
and differ in the offset. A loop that counts down to zero ends with `jned`, which
decrements the counter and jumps.

## Limits

- The compiler makes no interrupt or trap vector tables.
- C++ exceptions are off, and the target does not support them. Thread-local
  variables are an error.
- The compiler does not use the `loop` instruction or packed arithmetic on its
  own.
