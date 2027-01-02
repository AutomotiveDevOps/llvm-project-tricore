//===-- TriCoreRegisterInfo.td - TriCore registers --*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Reference: TriCore EABI v2.9, Table 4-9 (DWARF numbers); architecture manual
// volume 2, 1.3 Table 8 (register pairs); TC-ISA-002.
//
//===----------------------------------------------------------------------===//

class TriCoreReg<bits<4> enc, string n, list<Register> subregs = []>
    : Register<n> {
  let Namespace = "TriCore";
  let HWEncoding{3-0} = enc;
  let SubRegs = subregs;
}

let Namespace = "TriCore" in {
def sub_even : SubRegIndex<32>;
def sub_odd : SubRegIndex<32, 32>;
}

foreach i = 0...15 in {
  def D#i : TriCoreReg<i, "d"#i>, DwarfRegNum<[i]>;
  // A10 is the stack pointer. GNU tools print it as %sp.
  def A#i : TriCoreReg<i, !if(!eq(i, 10), "sp", "a"#i)>,
            DwarfRegNum<[!add(i, 16)]>;
}

// 64-bit pairs. The even register holds the least significant word.
let SubRegIndices = [sub_even, sub_odd], CoveredBySubRegs = 1 in
foreach i = 0...7 in {
  defvar e = !mul(i, 2);
  def E#e : TriCoreReg<e, "e"#e, [!cast<Register>("D"#e),
                                  !cast<Register>("D"#!add(e, 1))]>,
            DwarfRegNum<[!add(i, 32)]>;
  def P#e : TriCoreReg<e, "p"#e, [!cast<Register>("A"#e),
                                  !cast<Register>("A"#!add(e, 1))]>;
}

def PSW : TriCoreReg<0, "psw">, DwarfRegNum<[40]>;
def PCXI : TriCoreReg<0, "pcxi">, DwarfRegNum<[41]>;
def PC : TriCoreReg<0, "pc">, DwarfRegNum<[42]>;
def FCX : TriCoreReg<0, "fcx">, DwarfRegNum<[43]>;

// Allocation order: registers that a call does not preserve come first.
def DR : RegisterClass<"TriCore", [i32, f32], 32, (add (sequence "D%u", 0, 7),
                                                       D15,
                                                       (sequence "D%u", 8, 14))>;
def AR : RegisterClass<"TriCore", [i32], 32, (add (sequence "A%u", 2, 7),
                                                  A15,
                                                  (sequence "A%u", 12, 14),
                                                  A0, A1, A8, A9, A10, A11)>;
// The EABI aligns 64-bit types to 4 bytes. No 64-bit type is legal, so a pair in
// one register is untyped, also as an operand of inline assembly.
def ER : RegisterClass<"TriCore", [untyped], 32,
                       (add E0, E2, E4, E6, E14, E8, E10, E12)> {
  let Size = 64;
}
def PR : RegisterClass<"TriCore", [untyped], 32,
                       (add P2, P4, P6, P14, P12, P0, P8, P10)> {
  let Size = 64;
}
def PSWR : RegisterClass<"TriCore", [i32], 32, (add PSW)> {
  let isAllocatable = 0;
  let CopyCost = -1;
}
