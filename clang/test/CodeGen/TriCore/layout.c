// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -fshort-enums -funsigned-bitfields -fsyntax-only -verify %s
// expected-no-diagnostics

// The data layout of the TriCore EABI v2.9, section 2.1.
// Reference: TC-IR-001 to TC-IR-004.

#define SIZE(T, S, A)                                                          \
  _Static_assert(sizeof(T) == S, "size");                                      \
  _Static_assert(_Alignof(T) == A, "alignment")

SIZE(_Bool, 1, 1);
SIZE(short, 2, 2);
SIZE(int, 4, 4);
SIZE(long, 4, 4);
SIZE(long long, 8, 4);
SIZE(float, 4, 4);
SIZE(double, 8, 4);
SIZE(long double, 8, 4);
SIZE(void *, 4, 4);
SIZE(_Complex double, 16, 4);
_Static_assert((char)-1 < 0, "char is signed");

// The size of an enumeration holds its values as a signed integer.
enum e1 { e1_a = 127 };
enum e2 { e2_a = 128 };
enum e3 { e3_a = -128, e3_b = 127 };
enum e4 { e4_a = 32767 };
enum e5 { e5_a = 32768 };
enum e6 { e6_a = 0x80000000u };
SIZE(enum e1, 1, 1);
SIZE(enum e2, 2, 2);
SIZE(enum e3, 1, 1);
SIZE(enum e4, 2, 2);
SIZE(enum e5, 4, 4);
SIZE(enum e6, 4, 4);

// A structure that is larger than one byte has at least halfword alignment.
struct c1 { char a; };
struct c2 { char a[2]; };
struct c3 { char a[3]; };
struct c3n { struct c1 a; struct c3 b; };
union u3 { char a[3]; };
struct c4 { char a; int b; };
struct __attribute__((packed)) c5 { char a; int b; };
#pragma pack(1)
struct c6 { char a; int b; };
#pragma pack()
SIZE(struct c1, 1, 1);
SIZE(struct c2, 2, 2);
SIZE(struct c3, 4, 2);
SIZE(struct c3n, 6, 2);
SIZE(union u3, 4, 2);
SIZE(struct c4, 8, 4);
SIZE(struct c5, 5, 1);
SIZE(struct c6, 5, 1);

// The width of a bit-field sets its alignment. The declared type does not.
struct b1 { int a : 3; unsigned b : 8; };
struct b2 { int a : 5; char b; };
struct b3 { char a; int b : 17; };
struct b4 { char a; int b : 25; };
struct b5 { long long a : 3; };
struct b6 { int a : 3; int : 0; int b : 3; };
struct b7 { char a; int : 20; };
struct b8 { int a : 8; };
SIZE(struct b1, 2, 2);
SIZE(struct b2, 2, 2);
SIZE(struct b3, 4, 4);
SIZE(struct b4, 8, 4);
SIZE(struct b5, 1, 1);
SIZE(struct b6, 2, 2);
SIZE(struct b7, 4, 4);
SIZE(struct b8, 1, 1);
_Static_assert(__builtin_offsetof(struct b2, b) == 1, "offset");
