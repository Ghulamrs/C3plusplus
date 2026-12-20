#include <cstdio>
int copies = 0, dtors = 0, evals = 0;
struct L { int r; long w; bool f; static L all() { evals++; L l = {7, 11, true}; return l; } static L none() { evals += 10; L l = {0, 0, false}; return l; } };
struct D { int v; ~D() { dtors++; } static D make(int x) { D d = {x}; return d; } };
struct Cp { int v; Cp(int x) : v(x) {} Cp(const Cp &o) : v(o.v + 1) { copies++; } };
struct Big { long a[6]; static Big fill(long x) { Big b = {{x, x, x, x, x, x + 1}}; return b; } };
struct Dbl { double a, b; };
template <class T> struct S {
    T base; L keep; Big bk;
    long flip(bool b) { L l = b ? L() : L::all(); return l.r + l.w + (l.f ? 100 : 0); }
    L give(bool b) { return b ? L::all() : L::none(); }
    long nested(int n) { L l = n == 0 ? L() : n == 1 ? L::all() : n == 2 ? keep : L::none(); return l.r * 1000 + l.w; }
    long lval(bool b) { L other = {1, 2, false}; L l = b ? keep : other; (b ? keep : other).r += 50; return l.r + keep.r + other.r; }
    long member(bool b) { return (b ? L::all() : keep).w + (b ? keep : L::all()).r; }
    long big(bool b) { Big x = b ? Big::fill(base) : bk; return x.a[0] + x.a[5]; }
    double dbl(bool b) { Dbl z = {0.5, 0.25}; Dbl d = b ? z : Dbl(); return d.a + d.b; }
    int cp(bool b) { Cp x(10); Cp c = b ? x : Cp(20); return c.v; }
    long arg(bool b) { return sum(b ? L::all() : L(), b ? keep : L::none()); }
    static long sum(L a, L c) { return a.r + a.w * 10 + c.r * 100 + c.w * 1000; }
};
int main() {
    S<int> s; s.base = 2; s.keep.r = 3; s.keep.w = 4; s.keep.f = true; s.bk = Big::fill(9);
    S<char> c; c.base = 'c'; c.keep.r = 5; c.keep.w = 6; c.keep.f = false; c.bk = Big::fill(1);
    long a1 = s.flip(true), a2 = s.flip(false), a3 = s.give(true).w, a4 = s.give(false).w, a5 = s.nested(0), a6 = s.nested(1), a7 = s.nested(2), a8 = s.nested(3);
    printf("%ld %ld %ld %ld %ld %ld %ld %ld %d\n", a1, a2, a3, a4, a5, a6, a7, a8, evals);
    long b1 = s.lval(true), b2 = s.lval(false), b3 = c.member(true), b4 = c.member(false), b5 = s.big(true), b6 = c.big(false);
    double b7 = s.dbl(true) + c.dbl(false);
    printf("%ld %ld %ld %ld %ld %ld %g\n", b1, b2, b3, b4, b5, b6, b7);
    int d1 = 0, d2 = 0, d3 = s.cp(true), d4 = c.cp(false); long d5 = s.arg(true), d6 = c.arg(false), d7 = 0, d8 = 0;
    printf("%d %d %d %d %ld %ld %ld %ld %d %d\n", d1, d2, d3 > 10, d4 >= 20, d5, d6, d7, d8, dtors > 0, evals);
    return 0;
}
