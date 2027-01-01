//===-- TriCoreInstrFormats.td - TriCore instruction formats --*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// One class per opcode format. The field names are those of the manual.
//
// Reference: architecture manual volume 2 (V1.2.2), 1.2.1 Table 5 and 1.2.2
// Table 6; plans/20270101_020043_tricore-llvm-backend.md, "Register model and
// instruction formats".
//
//===----------------------------------------------------------------------===//

// The parser tries the "Short" variant first and the "Wide" variant second, so
// an instruction with both lengths takes the 16-bit form when it fits.
class TriCoreInst<int bytes, dag outs, dag ins, string mnemonic, string ops>
    : Instruction {
  let Namespace = "TriCore";
  let Size = bytes;
  let OutOperandList = outs;
  let InOperandList = ins;
  let AsmString = !if(!empty(ops), mnemonic, mnemonic # "\t" # ops);
  let Pattern = [];
  let DecoderNamespace = "TriCore";
  let hasSideEffects = 0;
  let mayLoad = 0;
  let mayStore = 0;
}

class TriCoreInst16<dag outs, dag ins, string mnemonic, string ops>
    : TriCoreInst<2, outs, ins, mnemonic, ops> {
  field bits<16> Inst;
  field bits<16> SoftFail = 0;
  let AsmVariantName = "Short";
}

class TriCoreInst32<dag outs, dag ins, string mnemonic, string ops>
    : TriCoreInst<4, outs, ins, mnemonic, ops> {
  field bits<32> Inst;
  field bits<32> SoftFail = 0;
  let AsmVariantName = "Wide";
}

class TriCorePseudo<dag outs, dag ins, list<dag> pattern = []>
    : TriCoreInst<0, outs, ins, "", ""> {
  let Pattern = pattern;
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}

class FormatABS<bits<8> op1, bits<2> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<18> off18;
  bits<4> a;
  let Inst{31-28} = off18{9-6};
  let Inst{27-26} = op2;
  let Inst{25-22} = off18{13-10};
  let Inst{21-16} = off18{5-0};
  let Inst{15-12} = off18{17-14};
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatABSB<bits<8> op1, bits<2> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<18> off18;
  bits<1> b;
  bits<3> bpos3;
  let Inst{31-28} = off18{9-6};
  let Inst{27-26} = op2;
  let Inst{25-22} = off18{13-10};
  let Inst{21-16} = off18{5-0};
  let Inst{15-12} = off18{17-14};
  let Inst{11} = b;
  let Inst{10-8} = bpos3;
  let Inst{7-0} = op1;
}

class FormatB<bits<8> op1, dag outs, dag ins,
              string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<24> disp24;
  let Inst{31-16} = disp24{15-0};
  let Inst{15-8} = disp24{23-16};
  let Inst{7-0} = op1;
}

class FormatBIT<bits<8> op1, bits<2> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<5> pos2;
  bits<5> pos1;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-23} = pos2;
  let Inst{22-21} = op2;
  let Inst{20-16} = pos1;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatBO<bits<8> op1, bits<6> op2, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<10> off10;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = off10{9-6};
  let Inst{27-22} = op2;
  let Inst{21-16} = off10{5-0};
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatBOL<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<16> off16;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = off16{9-6};
  let Inst{27-22} = off16{15-10};
  let Inst{21-16} = off16{5-0};
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatBRC<bits<8> op1, bits<1> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<15> disp15;
  bits<4> const4;
  bits<4> a;
  let Inst{31} = op2;
  let Inst{30-16} = disp15;
  let Inst{15-12} = const4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatBRN<bits<7> op1, bits<1> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<15> disp15;
  bits<5> n;
  bits<4> a;
  let Inst{31} = op2;
  let Inst{30-16} = disp15;
  let Inst{15-12} = n{3-0};
  let Inst{11-8} = a;
  let Inst{7} = n{4};
  let Inst{6-0} = op1;
}

class FormatBRR<bits<8> op1, bits<1> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<15> disp15;
  bits<4> b;
  bits<4> a;
  let Inst{31} = op2;
  let Inst{30-16} = disp15;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRC<bits<8> op1, bits<7> op2, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<9> const9;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-21} = op2;
  let Inst{20-12} = const9;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRCPW<bits<8> op1, bits<2> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<5> pos;
  bits<5> width;
  bits<4> const4;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-23} = pos;
  let Inst{22-21} = op2;
  let Inst{20-16} = width;
  let Inst{15-12} = const4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRCR<bits<8> op1, bits<3> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<9> const9;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-21} = op2;
  let Inst{20-12} = const9;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRCRR<bits<8> op1, bits<3> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<4> const4;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-21} = op2;
  let Inst{20-16} = 0;
  let Inst{15-12} = const4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRCRW<bits<8> op1, bits<3> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<5> width;
  bits<4> const4;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-21} = op2;
  let Inst{20-16} = width;
  let Inst{15-12} = const4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRLC<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<16> const16;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-12} = const16;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRR<bits<8> op1, bits<8> op2, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<2> n;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-20} = op2;
  let Inst{19-18} = 0;
  let Inst{17-16} = n;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRR1<bits<8> op1, bits<10> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<2> n;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-18} = op2;
  let Inst{17-16} = n;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRR2<bits<8> op1, bits<12> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-16} = op2;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRPW<bits<8> op1, bits<2> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<5> pos;
  bits<5> width;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-23} = pos;
  let Inst{22-21} = op2;
  let Inst{20-16} = width;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRR<bits<8> op1, bits<4> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<2> n;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-20} = op2;
  let Inst{19-18} = 0;
  let Inst{17-16} = n;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRR1<bits<8> op1, bits<6> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<2> n;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-18} = op2;
  let Inst{17-16} = n;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRR2<bits<8> op1, bits<8> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-16} = op2;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRRR<bits<8> op1, bits<3> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-21} = op2;
  let Inst{20-16} = 0;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatRRRW<bits<8> op1, bits<3> op2, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> c;
  bits<4> d;
  bits<5> width;
  bits<4> b;
  bits<4> a;
  let Inst{31-28} = c;
  let Inst{27-24} = d;
  let Inst{23-21} = op2;
  let Inst{20-16} = width;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSYS<bits<8> op1, bits<6> op2, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst32<outs, ins, mnemonic, ops> {
  bits<4> a;
  let Inst{31-28} = 0;
  let Inst{27-22} = op2;
  let Inst{21-12} = 0;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSB<bits<8> op1, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<8> disp8;
  let Inst{15-8} = disp8;
  let Inst{7-0} = op1;
}

class FormatSBC<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> const4;
  bits<4> disp4;
  let Inst{15-12} = const4;
  let Inst{11-8} = disp4;
  let Inst{7-0} = op1;
}

class FormatSBR<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> disp4;
  let Inst{15-12} = b;
  let Inst{11-8} = disp4;
  let Inst{7-0} = op1;
}

class FormatSBRN<bits<8> op1, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> n;
  bits<4> disp4;
  let Inst{15-12} = n;
  let Inst{11-8} = disp4;
  let Inst{7-0} = op1;
}

class FormatSC<bits<8> op1, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<8> const8;
  let Inst{15-8} = const8;
  let Inst{7-0} = op1;
}

class FormatSLR<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> c;
  let Inst{15-12} = b;
  let Inst{11-8} = c;
  let Inst{7-0} = op1;
}

class FormatSLRO<bits<8> op1, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> off4;
  bits<4> c;
  let Inst{15-12} = off4;
  let Inst{11-8} = c;
  let Inst{7-0} = op1;
}

class FormatSR<bits<8> op1, bits<4> op2, dag outs, dag ins,
               string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> a;
  let Inst{15-12} = op2;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSRC<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> const4;
  bits<4> a;
  let Inst{15-12} = const4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSRO<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> off4;
  let Inst{15-12} = b;
  let Inst{11-8} = off4;
  let Inst{7-0} = op1;
}

class FormatSRR<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> a;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSRRS<bits<6> op1, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> a;
  bits<2> n;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-6} = n;
  let Inst{5-0} = op1;
}

class FormatSSR<bits<8> op1, dag outs, dag ins,
                string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> b;
  bits<4> a;
  let Inst{15-12} = b;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}

class FormatSSRO<bits<8> op1, dag outs, dag ins,
                 string mnemonic, string ops>
    : TriCoreInst16<outs, ins, mnemonic, ops> {
  bits<4> off4;
  bits<4> a;
  let Inst{15-12} = off4;
  let Inst{11-8} = a;
  let Inst{7-0} = op1;
}
