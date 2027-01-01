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
