#include <cstdio>
int built = 0, alls = 0;
struct L { int r = 5; long w = 9; bool f = false; static L all() { alls++; L l; l.r = 7; l.w = 11; l.f = true; return l; } };
struct C { int v; C() : v(3) { built++; } explicit C(int x) : v(x) { built += 10; } static C mk(int x) { C c(x); return c; } };
struct W { double a = 1.5; long long b[5] = {1, 2, 3, 4, 5}; static W all() { W w; w.a = 2.5; w.b[4] = 50; return w; } };
struct T1 { char c = 'q'; static T1 all() { T1 t; t.c = 'z'; return t; } };
template <class T> struct S {
    T base;
    L keepL; C keepC;
    long flip(bool b) { L l = b ? L() : L::all(); return l.r + l.w + (l.f ? 100 : 0); }
    long flop(bool b) { L l = b ? L::all() : L(); return l.r + l.w + (l.f ? 100 : 0); }
    long two(bool b) { L l = b ? L() : L(); l.r += base; return l.r + l.w; }
    long calls(bool b) { L l = b ? L::all() : L::all(); return l.r + alls; }
    long kept(bool b) { L k = L::all(); k.w = base; L l = b ? k : L(); return l.r + l.w + (l.f ? 100 : 0); }
    long keptR(bool b) { L l = b ? L() : keepL; return l.r + l.w; }
    int ctor(bool b) { C c = b ? C() : C::mk(40); return c.v; }
    int ctorK(bool b) { C c = b ? keepC : C(); return c.v; }
    double wide(bool b) { W w = b ? W() : W::all(); return w.a + w.b[4] + w.b[0]; }
    int tiny(bool b) { T1 t = b ? T1() : T1::all(); return t.c; }
    L give(bool b) { return b ? L::all() : L(); }
    long assign(bool b) { L l; l.r = 1; l = b ? L() : L::all(); return l.r + l.w; }
    long nest(int n) { L l = n > 1 ? L() : L::all(); L m = n > 0 ? l : L(); return l.r * 100 + m.r; }
};
int main() {
    S<int> s; s.base = 2; s.keepL.r = 30; S<long long> q; q.base = 1LL << 20; q.keepL.w = 70;
    built = 0;
    long a1 = s.flip(true), a2 = s.flip(false), a3 = s.flop(true), a4 = s.flop(false), a5 = s.two(true), a6 = q.two(false), a7 = s.calls(true), a8 = s.calls(false);
    printf("%ld %ld %ld %ld %ld %ld %ld %ld %d\n", a1, a2, a3, a4, a5, a6, a7, a8, alls);
    long b1 = s.kept(true), b2 = q.kept(false), b3 = s.keptR(true), b4 = s.keptR(false), b5 = q.keptR(false);
    int c1 = s.ctor(true), c2 = built, c3 = s.ctor(false), c4 = built, c5 = s.ctorK(true), c6 = built, c7 = q.ctorK(false), c8 = built;
    printf("%ld %ld %ld %ld %ld %d %d %d %d %d %d %d %d\n", b1, b2, b3, b4, b5, c1, c2, c3, c4, c5, c6, c7, c8);
    double d1 = s.wide(true), d2 = q.wide(false); int e1 = s.tiny(true), e2 = q.tiny(false);
    long f1 = s.give(true).w, f2 = s.give(false).w, f3 = s.assign(true), f4 = q.assign(false), f5 = s.nest(0), f6 = s.nest(1), f7 = q.nest(2);
    printf("%g %g %d %d %ld %ld %ld %ld %ld %ld %ld %d\n", d1, d2, e1, e2, f1, f2, f3, f4, f5, f6, f7, alls);
    return 0;
}
