// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc162p -fsyntax-only -verify %s
// Reference: TC-SEL-011.

__attribute__((target("arch=tc375"))) void chip(void) {}
__attribute__((target("no-fpu"))) void feature(void) {}
__attribute__((target("arch=tc999"))) void unknown_chip(void) {} // expected-warning {{unknown CPU 'tc999' in the 'target' attribute string; 'target' attribute ignored}}
__attribute__((target("cpu=tc375"))) void unknown_key(void) {}   // expected-warning {{unsupported 'cpu=tc375' in the 'target' attribute string; 'target' attribute ignored}}
__attribute__((target("dsp"))) void unknown_feature(void) {}     // expected-warning {{unsupported 'dsp' in the 'target' attribute string; 'target' attribute ignored}}
