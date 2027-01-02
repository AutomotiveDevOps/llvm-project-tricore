// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -fsyntax-only -verify %s
// RUN: %clang_cc1 -triple x86_64-linux-gnu -fsyntax-only -Wunknown-pragmas -verify=other %s

// The errors of "#pragma section" for TriCore.
// Reference: plans/20270101_214109_tricore-firmware-fixes.md, "Section pragma".

// other-warning@+1 {{unknown pragma ignored}}
#pragma section

// expected-note@+2 {{#pragma entered here}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".a" ax
// expected-error@+2 {{missing '#pragma section' to end the previous code section}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".b" ax
// other-warning@+1 {{unknown pragma ignored}}
#pragma section

// expected-note@+2 {{#pragma entered here}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".d" aw
// expected-error@+2 {{missing '#pragma section' to end the previous data section}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".e" a
// other-warning@+1 {{unknown pragma ignored}}
#pragma section

// expected-error@+2 {{unsupported flags 'R' in '#pragma section'; expected ax, a, aw or awB}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".f" R
// expected-error@+2 {{section alignment is not supported in '#pragma section'}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".g" aw 64
// expected-error@+2 {{unexpected token in '#pragma section'}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".h" aw, x
// expected-error@+2 {{expected string literal in pragma section}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section code "traptab"

// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".a" ax
// other-warning@+1 {{unknown pragma ignored}}
#pragma section
// expected-error@+3 {{this causes a section type conflict with a prior #pragma section}}
// expected-note@12 {{#pragma entered here}}
// other-warning@+1 {{unknown pragma ignored}}
#pragma section ".a" aw
