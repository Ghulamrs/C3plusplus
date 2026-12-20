#include <cstdio>
enum Op { Add, Sub, Mul = 10, Neg = -3 };
enum class Kind : unsigned char { A = 1, B = 200 };
const int kSeven = 7;
struct Gone { static int n; ~Gone() { n++; } };
int Gone::n = 0;
struct AsInt { int v; operator int() const { return v; } };
template <class F> F arith(Op op, F l, F r) {
    switch (op) {
    case Add: l += r;
    case Sub: { Gone g; l -= r; break; }
    default: l = -l; break;
    case Mul: return l * r;
    case Neg: { Gone g; return -r; }
    }
    return l;
}
template <class T> int kinds(Kind k, T t) {
    switch (k) { case Kind::A: return (int)t + 1; case Kind::B: return (int)t + 2; }
    return 0;
}
template <class T> int labels(long long n, T t) {
    switch (n) {
    case -1: return 1; case 'a': return 2; case 1 << 4: return 3; case kSeven: return 4; case sizeof(int) * 25: return 5;
    case (true ? 40 : 41): return 6; case 1LL << 40: return 7; case ~0x7f: return 8; case +Mul: return 9; case Add - 5: return 10;
    case 0x7fffffff: return 11; case -2147483647 - 1: return 12; case '\n' + 1000: return 13;
    }
    return (int)sizeof(t);
}
template <class T> int conv(AsInt a, T t) { switch (a) { case 3: return 30; case 4: t += 1; default: return (int)t; } }
template <class T> int nested(int a, int b, T t) {
    int r = 0;
    for (int i = 0; i < 4; i++) {
        switch (a) { case 0: continue; case 1: switch (b) { case 1: r += 100; break; default: r += 1; } break; case 2: r += (int)t; if (i == 2) break; r += 1000; }
        r += 10;
    }
    return r;
}
int main() {
    printf("%g %g %g %g %d %d %d\n", arith(Add, 7.5, 2.0), arith(Sub, 7.5f, 2.0f), arith(Mul, 1.5, 4.0), arith(Neg, 1.0, 5.0), arith((Op)99, 3, 1), arith(Add, 9LL, 4LL) == 1, 0);
    printf("%d\n", Gone::n);
    printf("%d %d %d\n", kinds(Kind::A, 2.5), kinds(Kind::B, 'a'), kinds((Kind)7, 1));
    long long ns[] = {-1, 'a', 16, 7, 100, 40, 1LL << 40, ~0x7f, 10, -5, 0x7fffffff, -2147483647 - 1, 1010, 5};
    for (int i = 0; i < 14; i++) printf("%d ", labels(ns[i], (short)1) + labels(ns[i], 1.0));
    AsInt a3 = {3}, a4 = {4}, a5 = {5};
    printf("\n%d %d %d %d %d %d\n", conv(a3, 1), conv(a4, 1.5), conv(a5, 'c'), nested(0, 0, 1), nested(1, 1, 2.0), nested(2, 0, 7L) + nested(1, 3, 0));
    return 0;
}
