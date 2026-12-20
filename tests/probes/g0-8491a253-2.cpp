#include <cstdio>
int byRef = 0, byVal = 0, byOp = 0, dtorD = 0;
struct D1 { int v; };
struct D2 { int v; };
struct D3 { int v; ~D3() { dtorD++; } };
struct C;
struct D4 { int v; operator C() const; };
struct C {
    int v;
    C(int x) : v(x) {}
    C(const D1 &d) : v(d.v + 10) { byRef++; }
    C(D2 d) : v(d.v + 20) { byVal++; }
    C(const D3 &d) : v(d.v + 30) { byRef++; }
    bool operator!=(const C &o) const { return v != o.v; }
    bool operator<(const C &o) const { return v < o.v; }
};
D4::operator C() const { byOp++; return C(v + 40); }
struct E { int v; explicit E(const D1 &d) : v(d.v + 50) {} E(long x) : v((int)x) {} bool operator!=(const E &o) const { return v != o.v; } };
template <class T> struct Src {
    T base;
    D1 d1() const { D1 d = {(int)base}; return d; }
    D2 d2() const { D2 d = {(int)base}; return d; }
    D3 d3() const { D3 d = {(int)base}; return d; }
    D4 d4() const { D4 d = {(int)base}; return d; }
};
template <class T> struct Use {
    typedef C target;
    Src<T> s;
    int locals() { target a = s.d1(); target b = s.d2(); target c = s.d3(); target d = s.d4(); target e(s.d1()); return a.v + b.v * 100 + c.v * 10000 + (d.v + e.v) * 1000000; }
    int ops(target x) { return (x != s.d1()) + (x != s.d2()) * 2 + (x != s.d3()) * 4 + (x != s.d4()) * 8 + (x < s.d1()) * 16 + (x < s.d4()) * 32; }
    int casts() { return target(s.d1()).v + target(s.d2()).v + ((target)s.d3()).v + static_cast<target>(s.d4()).v; }
    int expl() { E e(s.d1()); E f = E(s.d1()); return e.v + f.v + (e != E(s.d1())); }
    target ret(int k) { if (k == 1) return s.d1(); if (k == 2) return s.d2(); if (k == 3) return s.d3(); return s.d4(); }
};
int main() {
    Use<int> u = {{1}}; Use<double> w = {{2.5}};
    int a = u.locals(), b = w.locals(), c = u.ops(C(11)), d = w.ops(C(42)), e = u.casts(), f = w.casts(), g = u.expl(), h = w.expl();
    int r = u.ret(1).v + u.ret(2).v * 100 + w.ret(3).v * 10000 + w.ret(4).v * 1000000;
    printf("%d %d %d %d %d %d %d %d %d\n", a, b, c, d, e, f, g, h, r);
    printf("%d %d %d %d\n", byRef, byVal, byOp, dtorD);
    return 0;
}
