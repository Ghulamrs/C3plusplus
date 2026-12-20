#include <cstdio>
#include <map>
#include <utility>
static int defs, vals, pushes, dtors;
static int next() { return ++defs; }
struct Value { long a; Value() : a(7) { vals++; } };
struct Pushed {
    Value v; int at; int xmm;
    Pushed(Value v = Value(), int at = next(), int xmm = -1) : v(v), at(at), xmm(xmm) { pushes++; }
};
struct One { int k; explicit One(int x = next() * 100) : k(x) {} };
struct WithD { int k; WithD(int x = 5) : k(x) {} ~WithD() { dtors++; } };
struct Plain { int a; double b; };
template <class A, class B> struct P {
    A a; B b;
    P() : a(), b() {}
    P(int) : b(), a() {}
};
template <class A, class B, class C> struct Three { A a; B b; C c; Three() : a(), b(), c() {} };
int main() {
    std::map<long long, Pushed> temps;
    temps[3].at += 10;
    temps[4];
    std::printf("%ld %d %d d%d v%d p%d\n", temps[3].v.a, temps[3].at, temps[4].at + temps[4].xmm, defs, vals, pushes);
    { P<int, Pushed> p; P<Pushed, One> q; P<Plain, WithD> r(1); P<One, One> s(2);
      std::printf("%d %d %d %d %d %g %d %d %d d%d v%d p%d\n", p.a, p.b.at, q.a.at, q.b.k, r.a.a, r.a.b, r.b.k, s.a.k, s.b.k, defs, vals, pushes); }
    Three<Pushed, int, Pushed> t;
    std::pair<Pushed, One> pr;
    std::pair<const int, Pushed> cp;
    std::printf("%d %d %d %d %d %d %d d%d v%d p%d dt%d\n", t.a.at, t.b, t.c.at, pr.first.at, pr.second.k, cp.first, cp.second.at, defs, vals, pushes, dtors);
    return 0;
}
