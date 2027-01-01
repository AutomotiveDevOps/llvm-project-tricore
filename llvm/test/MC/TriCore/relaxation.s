## 16-bit branches grow only when the target is out of reach.
## Reference: TC-MC-010, TC-MC-011.

# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj %s -o %t
# RUN: llvm-objdump -d %t | FileCheck %s
# RUN: not llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj --defsym=FAR=1 \
# RUN:   %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=FAR

## The second encoding of JEQ and JNE covers 32 to 62 bytes.
# CHECK-LABEL: <eq30>:
# CHECK-NEXT: 1e 2f jeq %d15, 0x2, {{.*}} <eq30+0x1e>
eq30:
  jeq %d15, 2, eq30+30
  .space 62
# CHECK-LABEL: <eq32>:
# CHECK-NEXT: 9e 20 jeq %d15, 0x2, {{.*}} <eq32+0x20>
eq32:
  jeq %d15, 2, eq32+32
  .space 62
# CHECK-LABEL: <eq62>:
# CHECK-NEXT: be 3f jeq %d15, %d3, {{.*}} <eq62+0x3e>
eq62:
  jeq %d15, %d3, eq62+62
  .space 62
# CHECK-LABEL: <eq64>:
# CHECK-NEXT: df 2f 20 00 jeq %d15, 0x2, {{.*}} <eq64+0x40>
eq64:
  jeq %d15, 2, eq64+64
  .space 64
# CHECK-LABEL: <ne64>:
# CHECK-NEXT: 5f 3f 20 80 jne %d15, %d3, {{.*}} <ne64+0x40>
ne64:
  jne %d15, %d3, ne64+64
  .space 64

## Comparisons with zero become comparisons with a constant.
# CHECK-LABEL: <zero>:
# CHECK-NEXT: df 03 {{.*}} jeq %d3, 0x0,
# CHECK-NEXT: df 03 {{.*}} jne %d3, 0x0,
# CHECK-NEXT: ff 03 {{.*}} jge %d3, 0x0,
# CHECK-NEXT: ff 13 {{.*}} jge %d3, 0x1,
# CHECK-NEXT: bf 13 {{.*}} jlt %d3, 0x1,
# CHECK-NEXT: bf 03 {{.*}} jlt %d3, 0x0,
# CHECK-NEXT: bd 03 {{.*}} jz.a %a3,
# CHECK-NEXT: bd 03 {{.*}} jnz.a %a3,
# CHECK-NEXT: 6f 3f {{.*}} jz.t %d15, 0x3,
# CHECK-NEXT: 6f 3f {{.*}} jnz.t %d15, 0x3,
zero:
  jz    %d3, end
  jnz   %d3, end
  jgez  %d3, end
  jgtz  %d3, end
  jlez  %d3, end
  jltz  %d3, end
  jz.a  %a3, end
  jnz.a %a3, end
  jz.t  %d15, 3, end
  jnz.t %d15, 3, end
## These reach 254 bytes.
# CHECK-NEXT: 6e {{..}} jz %d15,
# CHECK-NEXT: ee {{..}} jnz %d15,
# CHECK-NEXT: 3c {{..}} j
# CHECK-NEXT: 5c {{..}} call
  jz    %d15, end
  jnz   %d15, end
  j     end
  call  end
  .space 200
end:
# CHECK-LABEL: <near>:
# CHECK:      fc 3f loop %a3, {{.*}} <near>
# CHECK:      fd 30 ee 7f loop %a3, {{.*}} <near>
near:
  nop
  loop  %a3, near
  .space 32
  loop  %a3, near

.ifdef FAR
# FAR: [[#@LINE+1]]:{{.*}}: error: branch target out of range
  jeq   %d1, %d2, far
# FAR: error: branch target is not aligned to 2 bytes
  jeq   %d1, %d2, far-39999
  .space 40000
far:
.endif
