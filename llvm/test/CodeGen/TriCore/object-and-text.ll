; The object file is the same with and without the assembler.
; RUN: llc -mtriple=tricore -mcpu=tc162p -filetype=obj %S/control-flow.ll -o %t1.o
; RUN: llc -mtriple=tricore -mcpu=tc162p %S/control-flow.ll -o %t.s
; RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %t.s -o %t2.o
; RUN: llvm-objdump -d -r %t1.o | tail -n +3 > %t1.txt
; RUN: llvm-objdump -d -r %t2.o | tail -n +3 > %t2.txt
; RUN: diff %t1.txt %t2.txt
; RUN: FileCheck %s < %t1.txt

; CHECK-LABEL: <loop>:
; CHECK: jnz
