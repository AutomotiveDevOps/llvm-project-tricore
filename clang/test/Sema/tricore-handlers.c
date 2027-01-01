// RUN: %clang_cc1 -triple tricore -target-cpu tc162p -fsyntax-only -verify %s
// RUN: %clang_cc1 -triple tricore -target-cpu tc162p -fsyntax-only -verify -x c++ -std=c++17 %s

// Requirements: TC-ABI-012.

#if !__has_attribute(interrupt_handler) || !__has_attribute(tricore_interrupt) || \
    !__has_attribute(tricore_trap)
#error "missing attribute"
#endif

enum Tin { One };

__attribute__((interrupt_handler)) void vector(void);
__attribute__((interrupt_handler)) void vector_tin(unsigned tin);
[[gnu::interrupt_handler]] void vector_standard(void);
__attribute__((tricore_interrupt)) void plain(void);
__attribute__((tricore_interrupt(0))) void lowest(void);
__attribute__((tricore_interrupt(255))) void highest(void);
[[clang::tricore_trap]] void trap(void);
__attribute__((tricore_trap)) void trap_tin(enum Tin tin);

__attribute__((tricore_interrupt(256))) void too_high(void); // expected-error {{'tricore_interrupt' attribute requires integer constant between 0 and 255 inclusive}}
__attribute__((tricore_interrupt(-1))) void negative(void); // expected-error {{requires integer constant between 0 and 255 inclusive}}
__attribute__((tricore_interrupt(1, 2))) void two(void); // expected-error {{'tricore_interrupt' attribute takes no more than 1 argument}}
__attribute__((tricore_trap(1))) void trap_number(void); // expected-error {{'tricore_trap' attribute takes no arguments}}

__attribute__((interrupt_handler)) int value(void); // expected-error {{a function with the attribute 'interrupt_handler' must return 'void' and have at most one integer parameter of up to 32 bits}}
__attribute__((tricore_interrupt)) void argument(int x); // expected-error {{a function with the attribute 'tricore_interrupt' must return 'void' and have no parameters}}
__attribute__((tricore_trap)) void wide(long long x); // expected-error {{a function with the attribute 'tricore_trap' must return 'void' and have at most one integer parameter of up to 32 bits}}
__attribute__((tricore_trap)) void pointer(int *x); // expected-error {{must return 'void'}}
__attribute__((tricore_trap)) void variadic(int x, ...); // expected-error {{must return 'void'}}

// GCC has another convention of this name.
__attribute__((interrupt)) void gnu(void); // expected-error {{the attribute 'interrupt' is not supported for TriCore; use 'interrupt_handler' if the code at the vector saves the lower context, or 'tricore_interrupt' if it only jumps to the function}}

__attribute__((tricore_trap)) int variable; // expected-error {{'tricore_trap' attribute only applies to functions}}
__attribute__((tricore_trap, naked)) void both(void); // expected-error {{'naked' and 'tricore_trap' attributes are not compatible}} expected-note {{conflicting attribute is here}}
__attribute__((tricore_trap, interrupt_handler)) void kinds(void); // expected-error {{'interrupt_handler' and 'tricore_trap' attributes are not compatible}} expected-note {{conflicting attribute is here}}

void (*const address)(void) = vector;

void call(void) {
  vector();     // expected-error {{interrupt service routine cannot be called directly}}
  plain();      // expected-error {{interrupt service routine cannot be called directly}}
  trap_tin(One); // expected-error {{interrupt service routine cannot be called directly}}
}

#ifdef __cplusplus
struct Driver {
  __attribute__((tricore_interrupt)) static void shared();
  __attribute__((tricore_interrupt)) void member(); // expected-error {{the attribute 'tricore_interrupt' cannot be applied to a non-static member function}}
};
#else
// The declaration that the iLLD macro IFX_INTERRUPT makes.
extern void __attribute__((interrupt_handler)) illd();
void illd(void) {}
#endif
