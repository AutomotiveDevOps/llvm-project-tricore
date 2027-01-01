// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -target-feature -fpu -emit-llvm-only -verify %s
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -target-feature -fpu -emit-llvm-only -verify -DMODE %s

#ifdef MODE
void mode(unsigned x) {
  __builtin_tricore_updfl(x); // expected-error {{'__builtin_tricore_updfl' needs target feature fpu}}
}
#else
float seed(float x) {
  return __builtin_tricore_qseed_f(x); // expected-error {{'__builtin_tricore_qseed_f' needs target feature fpu}}
}
#endif
