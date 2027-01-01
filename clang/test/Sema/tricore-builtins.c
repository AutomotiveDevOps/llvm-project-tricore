// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -fsyntax-only -verify %s

void registers(unsigned v) {
  __builtin_tricore_mtcr(0xfffc, v);
  (void)__builtin_tricore_mfcr(0);
  (void)__builtin_tricore_mfcr(0x10000); // expected-error {{argument value 65536 is outside the valid range [0, 65532]}}
  (void)__builtin_tricore_mfcr(0xfe2e);  // expected-error {{argument should be a multiple of 4}}
  (void)__builtin_tricore_mfcr(v);       // expected-error {{argument to '__builtin_tricore_mfcr' must be a constant integer}}
  __builtin_tricore_mtcr(-4, v);         // expected-error {{argument value 4294967292 is outside the valid range [0, 65532]}}
}

void traps(int n) {
  __builtin_tricore_syscall(0);
  __builtin_tricore_syscall(255);
  __builtin_tricore_syscall(256); // expected-error {{argument value 256 is outside the valid range [0, 255]}}
  __builtin_tricore_syscall(n);   // expected-error {{argument to '__builtin_tricore_syscall' must be a constant integer}}
}

// The shift of a product is 0 or 1, and SHUFFLE has a 9-bit constant.
int dsp(int a, int b, int n) {
  a = __builtin_tricore_mulr_q_uu(a, b, 1);
  a = __builtin_tricore_mulr_q_uu(a, b, 2); // expected-error {{argument value 2 is outside the valid range [0, 1]}}
  a = __builtin_tricore_mulr_q_uu(a, b, n); // expected-error {{argument to '__builtin_tricore_mulr_q_uu' must be a constant integer}}
  a = __builtin_tricore_shuffle(a, 511);
  a = __builtin_tricore_shuffle(a, 512); // expected-error {{argument value 512 is outside the valid range [0, 511]}}
  return __builtin_tricore_sh_h(a, n);
}
