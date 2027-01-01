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
- In GCC, `int32_t` is `long`. In Clang it is `int`. This changes the names of
  C++ functions that have such a parameter.

The EABI gives enumerations a signed type. Clang uses an unsigned type of the
same size if no value is negative, so that a narrow bit-field holds all values.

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

`address` is a constant multiple of 4 up to `0xfffc`. `number` is a constant up
to 255. `mtcr` does not add the `isync` that the architecture requires after it.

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

Floating-point, 64-bit division and other operations without an instruction call
functions of the compiler-rt builtins. Build the library with Clang:

```
cmake -G Ninja -S llvm -B build -C clang/cmake/caches/BaremetalTriCore.cmake \
  -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_PROJECTS="clang;lld"
ninja -C build clang lld builtins-tricore-unknown-none-eabi
```

The library goes into the resource directory of Clang, and the driver links it.
With `-nostdlib`, add `-lclang_rt.builtins`. All chips use the same library.

The library rounds to nearest, and it does not report floating-point exceptions.
It also converts half precision, for `__fp16`. There is no `_Float16`.

Some functions must come from elsewhere:

| Functions | Needed by | Source |
| --- | --- | --- |
| `memcpy`, `memmove`, `memset` | Copies and initialization, also in freestanding code | C library or the program |
| `sqrtf`, `fmodf` and others | The math builtins | C math library |
| `abort` | `__builtin_trap`, and overflow with `-ftrapv` | C library or the program |
| `__atomic_load_4` and others | Every atomic operation | The program |

The atomic functions must be atomic for all cores that share the memory. The
compiler-rt file `atomic.c` is not in the library, because its locks are
themselves atomic operations and would call these functions again.

The library has no startup code. Reset, the context save areas, the stack, the
copy of initialized data, the clearing of `.bss` and the watchdogs belong to the
program.

`llvm/utils/TriCore/check_runtime_symbols.py` accounts for every function that
the compiler can call.

## Limits

- There is no attribute for interrupt or trap handlers.
- C++ exceptions are off, and the target does not support them. Thread-local
  variables are an error.
- All floating-point and atomic operations call library functions.
