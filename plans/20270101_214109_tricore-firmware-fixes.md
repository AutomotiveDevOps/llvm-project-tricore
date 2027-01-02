# TriCore fixes that the firmware examples need

The three larger TC375 examples of tricore-rs (iLLD, XCP, FreeRTOS) did not run when Clang compiled them, and the FreeRTOS example needed 13.5 % more instructions than with GCC 13.4.1. This plan removes the four causes in the compiler, so that the examples need no workaround.

## Fixes

Volatile bit-fields: Clang reads a 32-bit peripheral register with a 16-bit access when the field fits into a halfword, and the device traps. A volatile bit-field is accessed with the width of its declared type, as the AAPCS does it and as GCC does with `-fstrict-volatile-bitfields`, which iLLD requires. The structures of the EABI can have an alignment of 2, so the backend also must not split a volatile word with this alignment. LD.W and ST.W allow it outside of the peripheral space (volume 1, 2.2.1), and in the peripheral space the address is aligned.

Section pragma: Clang ignores `#pragma section ".name" flags`, and the startup code, trap tables and boot headers of iLLD get lost. Clang accepts it for TriCore with the meaning that GCC gives it, found with GCC as a black box. An error is reported for what is not supported, because a wrong section makes an image that does not start.

Merged strings: GNU ld does not correct the address when a HI or LO relocation uses the section symbol of a section with the merge flag and an addend. The object writer keeps the symbol of the string instead.

Pointers in address registers: every 32-bit value is selected into a data register, and each use as an address needs MOV.A. A pass before register allocation moves connected pointer values to address registers when this removes more copies, weighted by block frequency, than it adds. LD.A and ST.A need an alignment of 4 (volume 1, Table 1), so an access with less stays in a data register.

## Section pragma

| Source | Meaning |
|---|---|
| `#pragma section ".n" ax` or `x` | Functions that are defined from here on |
| `#pragma section ".n" aw`, `w`, or no flags | Variables and constants, in one writable section |
| `#pragma section ".n" a` | Constants. Other variables keep their section, where GCC puts them into the read-only section with a warning |
| `#pragma section ".n" awB` | Variables without an initial value |
| `#pragma section` | Ends the pragma that was opened last. Without an open one it has no effect |
| Second pragma of the same kind before the end | Error, as in GCC |
| Other flags, an alignment, no string | Error |
| `__attribute__((section))` on a declaration | Has priority. GCC reports a conflict |

## Questions and assumed answers

The request was "Fix the LLVM backend", so these answers are assumptions.

| Question | Answer |
|---|---|
| Which repository and branch? | `llvm-project-tricore`, `tricore-backend`, where the backend is. `main` and `/opt` stay as they are. |
| Which faults? | The four that the comparison found. |
| Is a flag needed for the bit-field width? | No. It is the default, and `-fno-aapcs-bitfield-width` turns it off. |
| What about a volatile field that shares its word with a member that is no bit-field? | The access stays narrow, so that it does not touch the other member. |
| What about a volatile word with an alignment of 1? | It is still split, because no instruction can read it. |
| Is a plain access with an alignment of 2 split? | Yes, as before and as in GCC. The address could be a peripheral one. |
| Does the pragma apply with `-fms-extensions`? | No. There, `#pragma section` has its Microsoft meaning. |
| Is the alignment number of the pragma supported? | No. It is an error, not a silent loss. |
| Do string literals follow the pragma? | No, as in GCC. |
| Is GNU ld or LLD the reference for strings? | Both must work. GNU ld also garbles debug strings, so they get their own symbols too. |
| Does the pointer pass run at `-O0`? | No. |
| How is the gain measured? | Instructions on tricore-sim, which has no timing model. |
| Is the inline assembly of iLLD part of this? | No. 64-bit operands in "d" constraints are a difference from GCC that needs its own decision. |

## TODO

- [x] Save and commit this plan
- [x] Volatile bit-fields and volatile words with an alignment of 2
- [x] Section pragma
- [x] Symbols of merged strings
- [x] Pointers in address registers
- [x] Regression tests, differential tests and handler tests
- [x] Firmware examples without the workarounds, compared with GCC 13.4.1

## Results

Instructions per simulated second on tricore-sim, all cores. The simulator has no timing model, so this is not the execution time of a chip.

| Example for TC375 | GCC 13.4.1 | Clang before | Clang after | After compared with GCC |
|---|---|---|---|---|
| LED_Blink_XCP | 207,900 | 202,000 | 196,800 | -5.3 % |
| Full_Board_Demo | 220,800 | 203,400 | 197,600 | -10.5 % |
| SwitchPwmXCP_FreeRTOS | 638,400 | 724,500 | 615,600 | -3.6 % |

MOV.A instructions in the programs: 478 to 86, 725 to 125 and 762 to 91. GCC has 129, 172 and 144.

The examples use the original section pragmas and the unchanged objects of Clang. Only inline assembly of iLLD with 64-bit operands, and `$pcxi` in the FreeRTOS port, are still adapted. All simulator and XCP tests of the three examples pass.

Execution tests without a failure: 659 integer programs, 329 float programs, 76 handler programs and 240 DSP builtins.
