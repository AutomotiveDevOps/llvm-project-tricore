# RUN: llvm-mc -triple=tricore -mcpu=tc162p -show-encoding %s | FileCheck %s
# RUN: not llvm-mc -triple=tricore -mcpu=tc162p --defsym=ERR=1 %s 2>&1 | FileCheck %s --check-prefix=ERR

# The names of core registers in MFCR and MTCR.
# Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md, "Core registers"; TC-MC-002.

# CHECK: mtcr 65028, %d1
  mtcr $psw, %d1
# CHECK: mfcr %d4, 65024
  mfcr %d4, $PCXI

.ifdef ERR
# ERR: :[[#@LINE+1]]:13: error: unknown core register
  mfcr %d0, $nosuch
# The sources have different addresses.
# ERR: :[[#@LINE+1]]:13: error: unknown core register
  mfcr %d0, $pma0
# ERR: :[[#@LINE+1]]:{{[0-9]+}}: error:
  mov %d0, $pcxi
# ERR: :[[#@LINE+1]]:{{[0-9]+}}: error:
  mfcr %d0, $
.endif

# CHECK: mfcr %d0, 4144 {{.*}}encoding: [0x4d,0x00,0x03,0x01]
  mfcr %d0, $segen
# CHECK: mfcr %d0, 32768 {{.*}}encoding: [0x4d,0x00,0x00,0x08]
  mfcr %d0, $mmu_con
# CHECK: mfcr %d0, 32772 {{.*}}encoding: [0x4d,0x40,0x00,0x08]
  mfcr %d0, $mmu_asi
# CHECK: mfcr %d0, 32772 {{.*}}encoding: [0x4d,0x40,0x00,0x08]
  mfcr %d0, $task_asi
# CHECK: mfcr %d0, 32780 {{.*}}encoding: [0x4d,0xc0,0x00,0x08]
  mfcr %d0, $mmu_tva
# CHECK: mfcr %d0, 32784 {{.*}}encoding: [0x4d,0x00,0x01,0x08]
  mfcr %d0, $mmu_tpa
# CHECK: mfcr %d0, 32788 {{.*}}encoding: [0x4d,0x40,0x01,0x08]
  mfcr %d0, $mmu_tpx
# CHECK: mfcr %d0, 32792 {{.*}}encoding: [0x4d,0x80,0x01,0x08]
  mfcr %d0, $mmu_tfa
# CHECK: mfcr %d0, 32800 {{.*}}encoding: [0x4d,0x00,0x02,0x08]
  mfcr %d0, $mmu_tfas
# CHECK: mfcr %d0, 33028 {{.*}}encoding: [0x4d,0x40,0x10,0x08]
  mfcr %d0, $pma1
# CHECK: mfcr %d0, 33032 {{.*}}encoding: [0x4d,0x80,0x10,0x08]
  mfcr %d0, $pma2
# CHECK: mfcr %d0, 36864 {{.*}}encoding: [0x4d,0x00,0x00,0x09]
  mfcr %d0, $dcon2
# CHECK: mfcr %d0, 36872 {{.*}}encoding: [0x4d,0x80,0x00,0x09]
  mfcr %d0, $dcon1
# CHECK: mfcr %d0, 36876 {{.*}}encoding: [0x4d,0xc0,0x00,0x09]
  mfcr %d0, $smacon
# CHECK: mfcr %d0, 36880 {{.*}}encoding: [0x4d,0x00,0x01,0x09]
  mfcr %d0, $dstr
# CHECK: mfcr %d0, 36888 {{.*}}encoding: [0x4d,0x80,0x01,0x09]
  mfcr %d0, $datr
# CHECK: mfcr %d0, 36892 {{.*}}encoding: [0x4d,0xc0,0x01,0x09]
  mfcr %d0, $deadd
# CHECK: mfcr %d0, 36896 {{.*}}encoding: [0x4d,0x00,0x02,0x09]
  mfcr %d0, $diear
# CHECK: mfcr %d0, 36900 {{.*}}encoding: [0x4d,0x40,0x02,0x09]
  mfcr %d0, $dietr
# CHECK: mfcr %d0, 36928 {{.*}}encoding: [0x4d,0x00,0x04,0x09]
  mfcr %d0, $dcon0
# CHECK: mfcr %d0, 37376 {{.*}}encoding: [0x4d,0x00,0x20,0x09]
  mfcr %d0, $pstr
# CHECK: mfcr %d0, 37380 {{.*}}encoding: [0x4d,0x40,0x20,0x09]
  mfcr %d0, $pcon1
# CHECK: mfcr %d0, 37384 {{.*}}encoding: [0x4d,0x80,0x20,0x09]
  mfcr %d0, $pcon2
# CHECK: mfcr %d0, 37388 {{.*}}encoding: [0x4d,0xc0,0x20,0x09]
  mfcr %d0, $pcon0
# CHECK: mfcr %d0, 37392 {{.*}}encoding: [0x4d,0x00,0x21,0x09]
  mfcr %d0, $piear
# CHECK: mfcr %d0, 37396 {{.*}}encoding: [0x4d,0x40,0x21,0x09]
  mfcr %d0, $pietr
# CHECK: mfcr %d0, 37888 {{.*}}encoding: [0x4d,0x00,0x40,0x09]
  mfcr %d0, $compat
# CHECK: mfcr %d0, 40960 {{.*}}encoding: [0x4d,0x00,0x00,0x0a]
  mfcr %d0, $fpu_trap_con
# CHECK: mfcr %d0, 40964 {{.*}}encoding: [0x4d,0x40,0x00,0x0a]
  mfcr %d0, $fpu_trap_pc
# CHECK: mfcr %d0, 40968 {{.*}}encoding: [0x4d,0x80,0x00,0x0a]
  mfcr %d0, $fpu_trap_opc
# CHECK: mfcr %d0, 40976 {{.*}}encoding: [0x4d,0x00,0x01,0x0a]
  mfcr %d0, $fpu_trap_src1
# CHECK: mfcr %d0, 40980 {{.*}}encoding: [0x4d,0x40,0x01,0x0a]
  mfcr %d0, $fpu_trap_src2
# CHECK: mfcr %d0, 40984 {{.*}}encoding: [0x4d,0x80,0x01,0x0a]
  mfcr %d0, $fpu_trap_src3
# CHECK: mfcr %d0, 49152 {{.*}}encoding: [0x4d,0x00,0x00,0x0c]
  mfcr %d0, $dpr0_l
# CHECK: mfcr %d0, 49156 {{.*}}encoding: [0x4d,0x40,0x00,0x0c]
  mfcr %d0, $dpr0_u
# CHECK: mfcr %d0, 49160 {{.*}}encoding: [0x4d,0x80,0x00,0x0c]
  mfcr %d0, $dpr1_l
# CHECK: mfcr %d0, 49164 {{.*}}encoding: [0x4d,0xc0,0x00,0x0c]
  mfcr %d0, $dpr1_u
# CHECK: mfcr %d0, 49168 {{.*}}encoding: [0x4d,0x00,0x01,0x0c]
  mfcr %d0, $dpr2_l
# CHECK: mfcr %d0, 49172 {{.*}}encoding: [0x4d,0x40,0x01,0x0c]
  mfcr %d0, $dpr2_u
# CHECK: mfcr %d0, 49176 {{.*}}encoding: [0x4d,0x80,0x01,0x0c]
  mfcr %d0, $dpr3_l
# CHECK: mfcr %d0, 49180 {{.*}}encoding: [0x4d,0xc0,0x01,0x0c]
  mfcr %d0, $dpr3_u
# CHECK: mfcr %d0, 49184 {{.*}}encoding: [0x4d,0x00,0x02,0x0c]
  mfcr %d0, $dpr4_l
# CHECK: mfcr %d0, 49188 {{.*}}encoding: [0x4d,0x40,0x02,0x0c]
  mfcr %d0, $dpr4_u
# CHECK: mfcr %d0, 49192 {{.*}}encoding: [0x4d,0x80,0x02,0x0c]
  mfcr %d0, $dpr5_l
# CHECK: mfcr %d0, 49196 {{.*}}encoding: [0x4d,0xc0,0x02,0x0c]
  mfcr %d0, $dpr5_u
# CHECK: mfcr %d0, 49200 {{.*}}encoding: [0x4d,0x00,0x03,0x0c]
  mfcr %d0, $dpr6_l
# CHECK: mfcr %d0, 49204 {{.*}}encoding: [0x4d,0x40,0x03,0x0c]
  mfcr %d0, $dpr6_u
# CHECK: mfcr %d0, 49208 {{.*}}encoding: [0x4d,0x80,0x03,0x0c]
  mfcr %d0, $dpr7_l
# CHECK: mfcr %d0, 49212 {{.*}}encoding: [0x4d,0xc0,0x03,0x0c]
  mfcr %d0, $dpr7_u
# CHECK: mfcr %d0, 49216 {{.*}}encoding: [0x4d,0x00,0x04,0x0c]
  mfcr %d0, $dpr8_l
# CHECK: mfcr %d0, 49220 {{.*}}encoding: [0x4d,0x40,0x04,0x0c]
  mfcr %d0, $dpr8_u
# CHECK: mfcr %d0, 49224 {{.*}}encoding: [0x4d,0x80,0x04,0x0c]
  mfcr %d0, $dpr9_l
# CHECK: mfcr %d0, 49228 {{.*}}encoding: [0x4d,0xc0,0x04,0x0c]
  mfcr %d0, $dpr9_u
# CHECK: mfcr %d0, 49232 {{.*}}encoding: [0x4d,0x00,0x05,0x0c]
  mfcr %d0, $dpr10_l
# CHECK: mfcr %d0, 49236 {{.*}}encoding: [0x4d,0x40,0x05,0x0c]
  mfcr %d0, $dpr10_u
# CHECK: mfcr %d0, 49240 {{.*}}encoding: [0x4d,0x80,0x05,0x0c]
  mfcr %d0, $dpr11_l
# CHECK: mfcr %d0, 49244 {{.*}}encoding: [0x4d,0xc0,0x05,0x0c]
  mfcr %d0, $dpr11_u
# CHECK: mfcr %d0, 49248 {{.*}}encoding: [0x4d,0x00,0x06,0x0c]
  mfcr %d0, $dpr12_l
# CHECK: mfcr %d0, 49252 {{.*}}encoding: [0x4d,0x40,0x06,0x0c]
  mfcr %d0, $dpr12_u
# CHECK: mfcr %d0, 49256 {{.*}}encoding: [0x4d,0x80,0x06,0x0c]
  mfcr %d0, $dpr13_l
# CHECK: mfcr %d0, 49260 {{.*}}encoding: [0x4d,0xc0,0x06,0x0c]
  mfcr %d0, $dpr13_u
# CHECK: mfcr %d0, 49264 {{.*}}encoding: [0x4d,0x00,0x07,0x0c]
  mfcr %d0, $dpr14_l
# CHECK: mfcr %d0, 49268 {{.*}}encoding: [0x4d,0x40,0x07,0x0c]
  mfcr %d0, $dpr14_u
# CHECK: mfcr %d0, 49272 {{.*}}encoding: [0x4d,0x80,0x07,0x0c]
  mfcr %d0, $dpr15_l
# CHECK: mfcr %d0, 49276 {{.*}}encoding: [0x4d,0xc0,0x07,0x0c]
  mfcr %d0, $dpr15_u
# CHECK: mfcr %d0, 49280 {{.*}}encoding: [0x4d,0x00,0x08,0x0c]
  mfcr %d0, $dpr16_l
# CHECK: mfcr %d0, 49284 {{.*}}encoding: [0x4d,0x40,0x08,0x0c]
  mfcr %d0, $dpr16_u
# CHECK: mfcr %d0, 49288 {{.*}}encoding: [0x4d,0x80,0x08,0x0c]
  mfcr %d0, $dpr17_l
# CHECK: mfcr %d0, 49292 {{.*}}encoding: [0x4d,0xc0,0x08,0x0c]
  mfcr %d0, $dpr17_u
# CHECK: mfcr %d0, 53248 {{.*}}encoding: [0x4d,0x00,0x00,0x0d]
  mfcr %d0, $cpr0_l
# CHECK: mfcr %d0, 53252 {{.*}}encoding: [0x4d,0x40,0x00,0x0d]
  mfcr %d0, $cpr0_u
# CHECK: mfcr %d0, 53256 {{.*}}encoding: [0x4d,0x80,0x00,0x0d]
  mfcr %d0, $cpr1_l
# CHECK: mfcr %d0, 53260 {{.*}}encoding: [0x4d,0xc0,0x00,0x0d]
  mfcr %d0, $cpr1_u
# CHECK: mfcr %d0, 53264 {{.*}}encoding: [0x4d,0x00,0x01,0x0d]
  mfcr %d0, $cpr2_l
# CHECK: mfcr %d0, 53268 {{.*}}encoding: [0x4d,0x40,0x01,0x0d]
  mfcr %d0, $cpr2_u
# CHECK: mfcr %d0, 53272 {{.*}}encoding: [0x4d,0x80,0x01,0x0d]
  mfcr %d0, $cpr3_l
# CHECK: mfcr %d0, 53276 {{.*}}encoding: [0x4d,0xc0,0x01,0x0d]
  mfcr %d0, $cpr3_u
# CHECK: mfcr %d0, 53280 {{.*}}encoding: [0x4d,0x00,0x02,0x0d]
  mfcr %d0, $cpr4_l
# CHECK: mfcr %d0, 53284 {{.*}}encoding: [0x4d,0x40,0x02,0x0d]
  mfcr %d0, $cpr4_u
# CHECK: mfcr %d0, 53288 {{.*}}encoding: [0x4d,0x80,0x02,0x0d]
  mfcr %d0, $cpr5_l
# CHECK: mfcr %d0, 53292 {{.*}}encoding: [0x4d,0xc0,0x02,0x0d]
  mfcr %d0, $cpr5_u
# CHECK: mfcr %d0, 53296 {{.*}}encoding: [0x4d,0x00,0x03,0x0d]
  mfcr %d0, $cpr6_l
# CHECK: mfcr %d0, 53300 {{.*}}encoding: [0x4d,0x40,0x03,0x0d]
  mfcr %d0, $cpr6_u
# CHECK: mfcr %d0, 53304 {{.*}}encoding: [0x4d,0x80,0x03,0x0d]
  mfcr %d0, $cpr7_l
# CHECK: mfcr %d0, 53308 {{.*}}encoding: [0x4d,0xc0,0x03,0x0d]
  mfcr %d0, $cpr7_u
# CHECK: mfcr %d0, 53312 {{.*}}encoding: [0x4d,0x00,0x04,0x0d]
  mfcr %d0, $cpr8_l
# CHECK: mfcr %d0, 53316 {{.*}}encoding: [0x4d,0x40,0x04,0x0d]
  mfcr %d0, $cpr8_u
# CHECK: mfcr %d0, 53320 {{.*}}encoding: [0x4d,0x80,0x04,0x0d]
  mfcr %d0, $cpr9_l
# CHECK: mfcr %d0, 53324 {{.*}}encoding: [0x4d,0xc0,0x04,0x0d]
  mfcr %d0, $cpr9_u
# CHECK: mfcr %d0, 53328 {{.*}}encoding: [0x4d,0x00,0x05,0x0d]
  mfcr %d0, $cpr10_l
# CHECK: mfcr %d0, 53332 {{.*}}encoding: [0x4d,0x40,0x05,0x0d]
  mfcr %d0, $cpr10_u
# CHECK: mfcr %d0, 53336 {{.*}}encoding: [0x4d,0x80,0x05,0x0d]
  mfcr %d0, $cpr11_l
# CHECK: mfcr %d0, 53340 {{.*}}encoding: [0x4d,0xc0,0x05,0x0d]
  mfcr %d0, $cpr11_u
# CHECK: mfcr %d0, 53344 {{.*}}encoding: [0x4d,0x00,0x06,0x0d]
  mfcr %d0, $cpr12_l
# CHECK: mfcr %d0, 53348 {{.*}}encoding: [0x4d,0x40,0x06,0x0d]
  mfcr %d0, $cpr12_u
# CHECK: mfcr %d0, 53352 {{.*}}encoding: [0x4d,0x80,0x06,0x0d]
  mfcr %d0, $cpr13_l
# CHECK: mfcr %d0, 53356 {{.*}}encoding: [0x4d,0xc0,0x06,0x0d]
  mfcr %d0, $cpr13_u
# CHECK: mfcr %d0, 53360 {{.*}}encoding: [0x4d,0x00,0x07,0x0d]
  mfcr %d0, $cpr14_l
# CHECK: mfcr %d0, 53364 {{.*}}encoding: [0x4d,0x40,0x07,0x0d]
  mfcr %d0, $cpr14_u
# CHECK: mfcr %d0, 53368 {{.*}}encoding: [0x4d,0x80,0x07,0x0d]
  mfcr %d0, $cpr15_l
# CHECK: mfcr %d0, 53372 {{.*}}encoding: [0x4d,0xc0,0x07,0x0d]
  mfcr %d0, $cpr15_u
# CHECK: mfcr %d0, 57344 {{.*}}encoding: [0x4d,0x00,0x00,0x0e]
  mfcr %d0, $cpxe_0
# CHECK: mfcr %d0, 57348 {{.*}}encoding: [0x4d,0x40,0x00,0x0e]
  mfcr %d0, $cpxe_1
# CHECK: mfcr %d0, 57352 {{.*}}encoding: [0x4d,0x80,0x00,0x0e]
  mfcr %d0, $cpxe_2
# CHECK: mfcr %d0, 57356 {{.*}}encoding: [0x4d,0xc0,0x00,0x0e]
  mfcr %d0, $cpxe_3
# CHECK: mfcr %d0, 57360 {{.*}}encoding: [0x4d,0x00,0x01,0x0e]
  mfcr %d0, $dpre_0
# CHECK: mfcr %d0, 57364 {{.*}}encoding: [0x4d,0x40,0x01,0x0e]
  mfcr %d0, $dpre_1
# CHECK: mfcr %d0, 57368 {{.*}}encoding: [0x4d,0x80,0x01,0x0e]
  mfcr %d0, $dpre_2
# CHECK: mfcr %d0, 57372 {{.*}}encoding: [0x4d,0xc0,0x01,0x0e]
  mfcr %d0, $dpre_3
# CHECK: mfcr %d0, 57376 {{.*}}encoding: [0x4d,0x00,0x02,0x0e]
  mfcr %d0, $dpwe_0
# CHECK: mfcr %d0, 57380 {{.*}}encoding: [0x4d,0x40,0x02,0x0e]
  mfcr %d0, $dpwe_1
# CHECK: mfcr %d0, 57384 {{.*}}encoding: [0x4d,0x80,0x02,0x0e]
  mfcr %d0, $dpwe_2
# CHECK: mfcr %d0, 57388 {{.*}}encoding: [0x4d,0xc0,0x02,0x0e]
  mfcr %d0, $dpwe_3
# CHECK: mfcr %d0, 57408 {{.*}}encoding: [0x4d,0x00,0x04,0x0e]
  mfcr %d0, $cpxe_4
# CHECK: mfcr %d0, 57412 {{.*}}encoding: [0x4d,0x40,0x04,0x0e]
  mfcr %d0, $cpxe_5
# CHECK: mfcr %d0, 57416 {{.*}}encoding: [0x4d,0x80,0x04,0x0e]
  mfcr %d0, $cpxe_6
# CHECK: mfcr %d0, 57420 {{.*}}encoding: [0x4d,0xc0,0x04,0x0e]
  mfcr %d0, $cpxe_7
# CHECK: mfcr %d0, 57424 {{.*}}encoding: [0x4d,0x00,0x05,0x0e]
  mfcr %d0, $dpre_4
# CHECK: mfcr %d0, 57428 {{.*}}encoding: [0x4d,0x40,0x05,0x0e]
  mfcr %d0, $dpre_5
# CHECK: mfcr %d0, 57432 {{.*}}encoding: [0x4d,0x80,0x05,0x0e]
  mfcr %d0, $dpre_6
# CHECK: mfcr %d0, 57436 {{.*}}encoding: [0x4d,0xc0,0x05,0x0e]
  mfcr %d0, $dpre_7
# CHECK: mfcr %d0, 57440 {{.*}}encoding: [0x4d,0x00,0x06,0x0e]
  mfcr %d0, $dpwe_4
# CHECK: mfcr %d0, 57444 {{.*}}encoding: [0x4d,0x40,0x06,0x0e]
  mfcr %d0, $dpwe_5
# CHECK: mfcr %d0, 57448 {{.*}}encoding: [0x4d,0x80,0x06,0x0e]
  mfcr %d0, $dpwe_6
# CHECK: mfcr %d0, 57452 {{.*}}encoding: [0x4d,0xc0,0x06,0x0e]
  mfcr %d0, $dpwe_7
# CHECK: mfcr %d0, 58368 {{.*}}encoding: [0x4d,0x00,0x40,0x0e]
  mfcr %d0, $tps_con
# CHECK: mfcr %d0, 58372 {{.*}}encoding: [0x4d,0x40,0x40,0x0e]
  mfcr %d0, $tps_timer0
# CHECK: mfcr %d0, 58376 {{.*}}encoding: [0x4d,0x80,0x40,0x0e]
  mfcr %d0, $tps_timer1
# CHECK: mfcr %d0, 58380 {{.*}}encoding: [0x4d,0xc0,0x40,0x0e]
  mfcr %d0, $tps_timer2
# CHECK: mfcr %d0, 58448 {{.*}}encoding: [0x4d,0x00,0x45,0x0e]
  mfcr %d0, $tps_extim_class_en
# CHECK: mfcr %d0, 58452 {{.*}}encoding: [0x4d,0x40,0x45,0x0e]
  mfcr %d0, $tps_extim_stat
# CHECK: mfcr %d0, 58456 {{.*}}encoding: [0x4d,0x80,0x45,0x0e]
  mfcr %d0, $tps_extim_fcx
# CHECK: mfcr %d0, 61440 {{.*}}encoding: [0x4d,0x00,0x00,0x0f]
  mfcr %d0, $tr0_evt
# CHECK: mfcr %d0, 61444 {{.*}}encoding: [0x4d,0x40,0x00,0x0f]
  mfcr %d0, $tr0adr
# CHECK: mfcr %d0, 61444 {{.*}}encoding: [0x4d,0x40,0x00,0x0f]
  mfcr %d0, $tr0_adr
# CHECK: mfcr %d0, 61448 {{.*}}encoding: [0x4d,0x80,0x00,0x0f]
  mfcr %d0, $tr1_evt
# CHECK: mfcr %d0, 61452 {{.*}}encoding: [0x4d,0xc0,0x00,0x0f]
  mfcr %d0, $tr1adr
# CHECK: mfcr %d0, 61452 {{.*}}encoding: [0x4d,0xc0,0x00,0x0f]
  mfcr %d0, $tr1_adr
# CHECK: mfcr %d0, 61456 {{.*}}encoding: [0x4d,0x00,0x01,0x0f]
  mfcr %d0, $tr2evt
# CHECK: mfcr %d0, 61456 {{.*}}encoding: [0x4d,0x00,0x01,0x0f]
  mfcr %d0, $tr2_evt
# CHECK: mfcr %d0, 61460 {{.*}}encoding: [0x4d,0x40,0x01,0x0f]
  mfcr %d0, $tr2adr
# CHECK: mfcr %d0, 61460 {{.*}}encoding: [0x4d,0x40,0x01,0x0f]
  mfcr %d0, $tr2_adr
# CHECK: mfcr %d0, 61464 {{.*}}encoding: [0x4d,0x80,0x01,0x0f]
  mfcr %d0, $tr3evt
# CHECK: mfcr %d0, 61464 {{.*}}encoding: [0x4d,0x80,0x01,0x0f]
  mfcr %d0, $tr3_evt
# CHECK: mfcr %d0, 61468 {{.*}}encoding: [0x4d,0xc0,0x01,0x0f]
  mfcr %d0, $tr3adr
# CHECK: mfcr %d0, 61468 {{.*}}encoding: [0x4d,0xc0,0x01,0x0f]
  mfcr %d0, $tr3_adr
# CHECK: mfcr %d0, 61472 {{.*}}encoding: [0x4d,0x00,0x02,0x0f]
  mfcr %d0, $tr4evt
# CHECK: mfcr %d0, 61472 {{.*}}encoding: [0x4d,0x00,0x02,0x0f]
  mfcr %d0, $tr4_evt
# CHECK: mfcr %d0, 61476 {{.*}}encoding: [0x4d,0x40,0x02,0x0f]
  mfcr %d0, $tr4adr
# CHECK: mfcr %d0, 61476 {{.*}}encoding: [0x4d,0x40,0x02,0x0f]
  mfcr %d0, $tr4_adr
# CHECK: mfcr %d0, 61480 {{.*}}encoding: [0x4d,0x80,0x02,0x0f]
  mfcr %d0, $tr5_evt
# CHECK: mfcr %d0, 61484 {{.*}}encoding: [0x4d,0xc0,0x02,0x0f]
  mfcr %d0, $tr5_adr
# CHECK: mfcr %d0, 61488 {{.*}}encoding: [0x4d,0x00,0x03,0x0f]
  mfcr %d0, $tr6_evt
# CHECK: mfcr %d0, 61492 {{.*}}encoding: [0x4d,0x40,0x03,0x0f]
  mfcr %d0, $tr6_adr
# CHECK: mfcr %d0, 61496 {{.*}}encoding: [0x4d,0x80,0x03,0x0f]
  mfcr %d0, $tr7_evt
# CHECK: mfcr %d0, 61500 {{.*}}encoding: [0x4d,0xc0,0x03,0x0f]
  mfcr %d0, $tr7_adr
# CHECK: mfcr %d0, 64512 {{.*}}encoding: [0x4d,0x00,0xc0,0x0f]
  mfcr %d0, $cctrl
# CHECK: mfcr %d0, 64516 {{.*}}encoding: [0x4d,0x40,0xc0,0x0f]
  mfcr %d0, $ccnt
# CHECK: mfcr %d0, 64520 {{.*}}encoding: [0x4d,0x80,0xc0,0x0f]
  mfcr %d0, $icnt
# CHECK: mfcr %d0, 64524 {{.*}}encoding: [0x4d,0xc0,0xc0,0x0f]
  mfcr %d0, $m1cnt
# CHECK: mfcr %d0, 64528 {{.*}}encoding: [0x4d,0x00,0xc1,0x0f]
  mfcr %d0, $m2cnt
# CHECK: mfcr %d0, 64532 {{.*}}encoding: [0x4d,0x40,0xc1,0x0f]
  mfcr %d0, $m3cnt
# CHECK: mfcr %d0, 64768 {{.*}}encoding: [0x4d,0x00,0xd0,0x0f]
  mfcr %d0, $dbgsr
# CHECK: mfcr %d0, 64776 {{.*}}encoding: [0x4d,0x80,0xd0,0x0f]
  mfcr %d0, $exevt
# CHECK: mfcr %d0, 64780 {{.*}}encoding: [0x4d,0xc0,0xd0,0x0f]
  mfcr %d0, $crevt
# CHECK: mfcr %d0, 64784 {{.*}}encoding: [0x4d,0x00,0xd1,0x0f]
  mfcr %d0, $swevt
# CHECK: mfcr %d0, 64816 {{.*}}encoding: [0x4d,0x00,0xd3,0x0f]
  mfcr %d0, $trig_acc
# CHECK: mfcr %d0, 64832 {{.*}}encoding: [0x4d,0x00,0xd4,0x0f]
  mfcr %d0, $dms
# CHECK: mfcr %d0, 64836 {{.*}}encoding: [0x4d,0x40,0xd4,0x0f]
  mfcr %d0, $dcx
# CHECK: mfcr %d0, 64840 {{.*}}encoding: [0x4d,0x80,0xd4,0x0f]
  mfcr %d0, $dbgtcr
# CHECK: mfcr %d0, 65024 {{.*}}encoding: [0x4d,0x00,0xe0,0x0f]
  mfcr %d0, $pcxi
# CHECK: mfcr %d0, 65028 {{.*}}encoding: [0x4d,0x40,0xe0,0x0f]
  mfcr %d0, $psw
# CHECK: mfcr %d0, 65032 {{.*}}encoding: [0x4d,0x80,0xe0,0x0f]
  mfcr %d0, $pc
# CHECK: mfcr %d0, 65044 {{.*}}encoding: [0x4d,0x40,0xe1,0x0f]
  mfcr %d0, $syscon
# CHECK: mfcr %d0, 65048 {{.*}}encoding: [0x4d,0x80,0xe1,0x0f]
  mfcr %d0, $cpu_id
# CHECK: mfcr %d0, 65052 {{.*}}encoding: [0x4d,0xc0,0xe1,0x0f]
  mfcr %d0, $core_id
# CHECK: mfcr %d0, 65056 {{.*}}encoding: [0x4d,0x00,0xe2,0x0f]
  mfcr %d0, $biv
# CHECK: mfcr %d0, 65060 {{.*}}encoding: [0x4d,0x40,0xe2,0x0f]
  mfcr %d0, $btv
# CHECK: mfcr %d0, 65064 {{.*}}encoding: [0x4d,0x80,0xe2,0x0f]
  mfcr %d0, $isp
# CHECK: mfcr %d0, 65068 {{.*}}encoding: [0x4d,0xc0,0xe2,0x0f]
  mfcr %d0, $icr
# CHECK: mfcr %d0, 65080 {{.*}}encoding: [0x4d,0x80,0xe3,0x0f]
  mfcr %d0, $fcx
# CHECK: mfcr %d0, 65084 {{.*}}encoding: [0x4d,0xc0,0xe3,0x0f]
  mfcr %d0, $lcx
# CHECK: mfcr %d0, 65104 {{.*}}encoding: [0x4d,0x00,0xe5,0x0f]
  mfcr %d0, $cus_id
