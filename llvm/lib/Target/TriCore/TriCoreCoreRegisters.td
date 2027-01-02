//===-- TriCoreCoreRegisters.td - Core registers -----------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The names and addresses of the core special function registers, which MFCR and
// MTCR access.
//
// The sources are the architecture manual, volume 1, Table 21, and the register
// header of Infineon iLLD for TC3xx. A name for which these or GNU as have
// different addresses is not here: PMA0, TR0EVT, TR1EVT, and the load and
// current values of TPS_EXTIM. TR0_EVT and TR1_EVT are the names of iLLD.
//
// Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md, "Core
// registers"; TC-MC-002.
//
//===----------------------------------------------------------------------===//

include "llvm/TableGen/SearchableTable.td"

class CoreRegister<string name, bits<16> address> {
  string Name = name;
  bits<16> Address = address;
}

def CoreRegisters : GenericTable {
  let FilterClass = "CoreRegister";
  let Fields = ["Name", "Address"];
}

def lookupCoreRegister : SearchIndex {
  let Table = CoreRegisters;
  let Key = ["Name"];
}

def : CoreRegister<"SEGEN", 0x1030>;
def : CoreRegister<"MMU_CON", 0x8000>;
def : CoreRegister<"MMU_ASI", 0x8004>;
def : CoreRegister<"TASK_ASI", 0x8004>;
def : CoreRegister<"MMU_TVA", 0x800C>;
def : CoreRegister<"MMU_TPA", 0x8010>;
def : CoreRegister<"MMU_TPX", 0x8014>;
def : CoreRegister<"MMU_TFA", 0x8018>;
def : CoreRegister<"MMU_TFAS", 0x8020>;
def : CoreRegister<"PMA1", 0x8104>;
def : CoreRegister<"PMA2", 0x8108>;
def : CoreRegister<"DCON2", 0x9000>;
def : CoreRegister<"DCON1", 0x9008>;
def : CoreRegister<"SMACON", 0x900C>;
def : CoreRegister<"DSTR", 0x9010>;
def : CoreRegister<"DATR", 0x9018>;
def : CoreRegister<"DEADD", 0x901C>;
def : CoreRegister<"DIEAR", 0x9020>;
def : CoreRegister<"DIETR", 0x9024>;
def : CoreRegister<"DCON0", 0x9040>;
def : CoreRegister<"PSTR", 0x9200>;
def : CoreRegister<"PCON1", 0x9204>;
def : CoreRegister<"PCON2", 0x9208>;
def : CoreRegister<"PCON0", 0x920C>;
def : CoreRegister<"PIEAR", 0x9210>;
def : CoreRegister<"PIETR", 0x9214>;
def : CoreRegister<"COMPAT", 0x9400>;
def : CoreRegister<"FPU_TRAP_CON", 0xA000>;
def : CoreRegister<"FPU_TRAP_PC", 0xA004>;
def : CoreRegister<"FPU_TRAP_OPC", 0xA008>;
def : CoreRegister<"FPU_TRAP_SRC1", 0xA010>;
def : CoreRegister<"FPU_TRAP_SRC2", 0xA014>;
def : CoreRegister<"FPU_TRAP_SRC3", 0xA018>;
def : CoreRegister<"DPR0_L", 0xC000>;
def : CoreRegister<"DPR0_U", 0xC004>;
def : CoreRegister<"DPR1_L", 0xC008>;
def : CoreRegister<"DPR1_U", 0xC00C>;
def : CoreRegister<"DPR2_L", 0xC010>;
def : CoreRegister<"DPR2_U", 0xC014>;
def : CoreRegister<"DPR3_L", 0xC018>;
def : CoreRegister<"DPR3_U", 0xC01C>;
def : CoreRegister<"DPR4_L", 0xC020>;
def : CoreRegister<"DPR4_U", 0xC024>;
def : CoreRegister<"DPR5_L", 0xC028>;
def : CoreRegister<"DPR5_U", 0xC02C>;
def : CoreRegister<"DPR6_L", 0xC030>;
def : CoreRegister<"DPR6_U", 0xC034>;
def : CoreRegister<"DPR7_L", 0xC038>;
def : CoreRegister<"DPR7_U", 0xC03C>;
def : CoreRegister<"DPR8_L", 0xC040>;
def : CoreRegister<"DPR8_U", 0xC044>;
def : CoreRegister<"DPR9_L", 0xC048>;
def : CoreRegister<"DPR9_U", 0xC04C>;
def : CoreRegister<"DPR10_L", 0xC050>;
def : CoreRegister<"DPR10_U", 0xC054>;
def : CoreRegister<"DPR11_L", 0xC058>;
def : CoreRegister<"DPR11_U", 0xC05C>;
def : CoreRegister<"DPR12_L", 0xC060>;
def : CoreRegister<"DPR12_U", 0xC064>;
def : CoreRegister<"DPR13_L", 0xC068>;
def : CoreRegister<"DPR13_U", 0xC06C>;
def : CoreRegister<"DPR14_L", 0xC070>;
def : CoreRegister<"DPR14_U", 0xC074>;
def : CoreRegister<"DPR15_L", 0xC078>;
def : CoreRegister<"DPR15_U", 0xC07C>;
def : CoreRegister<"DPR16_L", 0xC080>;
def : CoreRegister<"DPR16_U", 0xC084>;
def : CoreRegister<"DPR17_L", 0xC088>;
def : CoreRegister<"DPR17_U", 0xC08C>;
def : CoreRegister<"CPR0_L", 0xD000>;
def : CoreRegister<"CPR0_U", 0xD004>;
def : CoreRegister<"CPR1_L", 0xD008>;
def : CoreRegister<"CPR1_U", 0xD00C>;
def : CoreRegister<"CPR2_L", 0xD010>;
def : CoreRegister<"CPR2_U", 0xD014>;
def : CoreRegister<"CPR3_L", 0xD018>;
def : CoreRegister<"CPR3_U", 0xD01C>;
def : CoreRegister<"CPR4_L", 0xD020>;
def : CoreRegister<"CPR4_U", 0xD024>;
def : CoreRegister<"CPR5_L", 0xD028>;
def : CoreRegister<"CPR5_U", 0xD02C>;
def : CoreRegister<"CPR6_L", 0xD030>;
def : CoreRegister<"CPR6_U", 0xD034>;
def : CoreRegister<"CPR7_L", 0xD038>;
def : CoreRegister<"CPR7_U", 0xD03C>;
def : CoreRegister<"CPR8_L", 0xD040>;
def : CoreRegister<"CPR8_U", 0xD044>;
def : CoreRegister<"CPR9_L", 0xD048>;
def : CoreRegister<"CPR9_U", 0xD04C>;
def : CoreRegister<"CPR10_L", 0xD050>;
def : CoreRegister<"CPR10_U", 0xD054>;
def : CoreRegister<"CPR11_L", 0xD058>;
def : CoreRegister<"CPR11_U", 0xD05C>;
def : CoreRegister<"CPR12_L", 0xD060>;
def : CoreRegister<"CPR12_U", 0xD064>;
def : CoreRegister<"CPR13_L", 0xD068>;
def : CoreRegister<"CPR13_U", 0xD06C>;
def : CoreRegister<"CPR14_L", 0xD070>;
def : CoreRegister<"CPR14_U", 0xD074>;
def : CoreRegister<"CPR15_L", 0xD078>;
def : CoreRegister<"CPR15_U", 0xD07C>;
def : CoreRegister<"CPXE_0", 0xE000>;
def : CoreRegister<"CPXE_1", 0xE004>;
def : CoreRegister<"CPXE_2", 0xE008>;
def : CoreRegister<"CPXE_3", 0xE00C>;
def : CoreRegister<"DPRE_0", 0xE010>;
def : CoreRegister<"DPRE_1", 0xE014>;
def : CoreRegister<"DPRE_2", 0xE018>;
def : CoreRegister<"DPRE_3", 0xE01C>;
def : CoreRegister<"DPWE_0", 0xE020>;
def : CoreRegister<"DPWE_1", 0xE024>;
def : CoreRegister<"DPWE_2", 0xE028>;
def : CoreRegister<"DPWE_3", 0xE02C>;
def : CoreRegister<"CPXE_4", 0xE040>;
def : CoreRegister<"CPXE_5", 0xE044>;
def : CoreRegister<"CPXE_6", 0xE048>;
def : CoreRegister<"CPXE_7", 0xE04C>;
def : CoreRegister<"DPRE_4", 0xE050>;
def : CoreRegister<"DPRE_5", 0xE054>;
def : CoreRegister<"DPRE_6", 0xE058>;
def : CoreRegister<"DPRE_7", 0xE05C>;
def : CoreRegister<"DPWE_4", 0xE060>;
def : CoreRegister<"DPWE_5", 0xE064>;
def : CoreRegister<"DPWE_6", 0xE068>;
def : CoreRegister<"DPWE_7", 0xE06C>;
def : CoreRegister<"TPS_CON", 0xE400>;
def : CoreRegister<"TPS_TIMER0", 0xE404>;
def : CoreRegister<"TPS_TIMER1", 0xE408>;
def : CoreRegister<"TPS_TIMER2", 0xE40C>;
def : CoreRegister<"TPS_EXTIM_CLASS_EN", 0xE450>;
def : CoreRegister<"TPS_EXTIM_STAT", 0xE454>;
def : CoreRegister<"TPS_EXTIM_FCX", 0xE458>;
def : CoreRegister<"TR0_EVT", 0xF000>;
def : CoreRegister<"TR0ADR", 0xF004>;
def : CoreRegister<"TR0_ADR", 0xF004>;
def : CoreRegister<"TR1_EVT", 0xF008>;
def : CoreRegister<"TR1ADR", 0xF00C>;
def : CoreRegister<"TR1_ADR", 0xF00C>;
def : CoreRegister<"TR2EVT", 0xF010>;
def : CoreRegister<"TR2_EVT", 0xF010>;
def : CoreRegister<"TR2ADR", 0xF014>;
def : CoreRegister<"TR2_ADR", 0xF014>;
def : CoreRegister<"TR3EVT", 0xF018>;
def : CoreRegister<"TR3_EVT", 0xF018>;
def : CoreRegister<"TR3ADR", 0xF01C>;
def : CoreRegister<"TR3_ADR", 0xF01C>;
def : CoreRegister<"TR4EVT", 0xF020>;
def : CoreRegister<"TR4_EVT", 0xF020>;
def : CoreRegister<"TR4ADR", 0xF024>;
def : CoreRegister<"TR4_ADR", 0xF024>;
def : CoreRegister<"TR5_EVT", 0xF028>;
def : CoreRegister<"TR5_ADR", 0xF02C>;
def : CoreRegister<"TR6_EVT", 0xF030>;
def : CoreRegister<"TR6_ADR", 0xF034>;
def : CoreRegister<"TR7_EVT", 0xF038>;
def : CoreRegister<"TR7_ADR", 0xF03C>;
def : CoreRegister<"CCTRL", 0xFC00>;
def : CoreRegister<"CCNT", 0xFC04>;
def : CoreRegister<"ICNT", 0xFC08>;
def : CoreRegister<"M1CNT", 0xFC0C>;
def : CoreRegister<"M2CNT", 0xFC10>;
def : CoreRegister<"M3CNT", 0xFC14>;
def : CoreRegister<"DBGSR", 0xFD00>;
def : CoreRegister<"EXEVT", 0xFD08>;
def : CoreRegister<"CREVT", 0xFD0C>;
def : CoreRegister<"SWEVT", 0xFD10>;
def : CoreRegister<"TRIG_ACC", 0xFD30>;
def : CoreRegister<"DMS", 0xFD40>;
def : CoreRegister<"DCX", 0xFD44>;
def : CoreRegister<"DBGTCR", 0xFD48>;
def : CoreRegister<"PCXI", 0xFE00>;
def : CoreRegister<"PSW", 0xFE04>;
def : CoreRegister<"PC", 0xFE08>;
def : CoreRegister<"SYSCON", 0xFE14>;
def : CoreRegister<"CPU_ID", 0xFE18>;
def : CoreRegister<"CORE_ID", 0xFE1C>;
def : CoreRegister<"BIV", 0xFE20>;
def : CoreRegister<"BTV", 0xFE24>;
def : CoreRegister<"ISP", 0xFE28>;
def : CoreRegister<"ICR", 0xFE2C>;
def : CoreRegister<"FCX", 0xFE38>;
def : CoreRegister<"LCX", 0xFE3C>;
def : CoreRegister<"CUS_ID", 0xFE50>;
