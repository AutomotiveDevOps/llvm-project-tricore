// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -fsyntax-only -verify %s

void registers(int x, int *p, long long w) {
  __asm__("# %0 %1" : : "d"(x), "a"(p) : "d15", "e14", "a12", "memory");
  __asm__("# %0" : "=d"(x));
  __asm__("# %0" : : "m"(w));
  __asm__("# %A0 %L0 %H0" : : "d"(w));
  __asm__("# %A0" : "=d"(w));
  __asm__("# %A0" : "+r"(w));
  __asm__("# %0" : : "a"(w)); // expected-error {{invalid input size for constraint 'a'}}
  __asm__("# %0" : "=a"(w));  // expected-error {{invalid output size for constraint '=a'}}
  __asm__("# %0" : : "q"(x)); // expected-error {{invalid input constraint 'q' in asm}}
  __asm__("" : : : "d16");    // expected-error {{unknown register name 'd16' in asm}}
}

void large(void) {
  struct { int a[3]; } s;
  __asm__("# %0" : "=d"(s)); // expected-error {{invalid output size for constraint '=d'}}
}

void immediates(int x) {
  __asm__("# %0 %1" : : "Ks4"(-8), "Ks4"(7));
  __asm__("# %0 %1" : : "Ksg"(-32768), "Kug"(65535));
  __asm__("# %0" : : "dKs9"(x));
  __asm__("# %0" : : "Ks4"(8));   // expected-error {{value '8' out of range for constraint 'Ks4'}}
  __asm__("# %0" : : "Ku4"(-1));  // expected-error {{value '-1' out of range for constraint 'Ku4'}}
  __asm__("# %0" : : "Kuh"(1));   // expected-error {{invalid input constraint 'Kuh' in asm}}
}
