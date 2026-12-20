#include <cstdio>
int live = 0, peak = 0, log_[16], nlog = 0;
struct Tr { int v; Tr(int x) : v(x) { live++; if (live > peak) peak = live; log_[nlog++] = v; } Tr(const Tr &o) : v(o.v) { live++; } ~Tr() { live--; log_[nlog++] = -v; } };
struct Base { int b; Base(int x = 1) : b(x) {} };
struct Der : Base { int d; Der(int x) : Base(x * 2), d(x) {} };
struct Exp { int v; explicit Exp(long x) : v((int)x + 1) {} explicit Exp(double x) : v((int)x + 100) {} };
int take(const Tr &a, const Tr &b) { return a.v * 10 + b.v; }
int takev(Exp e) { return e.v; }
template <class C> struct Uses {
    typedef typename C::tr tr; typedef typename C::base base; typedef typename C::exp exp;
    template <class A, class B> int two(A a, B b) { return take(tr(a), tr(b)) + live * 1000; }
    template <class A> int slice(const A &a) { return base(a).b + ((base)a).b * 10 + static_cast<base>(a).b * 100; }
    template <class A> int ex(A a) { return takev(exp(a)) + takev((exp)a) * 1000 + takev(static_cast<exp>(a)); }
    template <class A> int cond(A a) { return a > 2 ? tr(a).v : tr(-a).v + 50; }
    template <class A> int thrower(A a) { try { take(tr(a), a > 5 ? throw 3 : tr(a + 1)); } catch (int e) { return e + live; } return live + 20; }
};
struct Cfg { typedef Tr tr; typedef Base base; typedef Exp exp; };
int main() {
    Uses<Cfg> u;
    int r1 = u.two(1, 2), r2 = u.two('\3', 4L), r3 = u.slice(Der(7)), r4 = u.ex(5), r5 = u.ex(2.5), r6 = u.cond(9), r7 = u.cond(1), r8 = u.thrower(7), r9 = u.thrower(1);
    printf("%d %d %d %d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6, r7, r8, r9);
    printf("%d %d %d:", live, peak, nlog);
    for (int i = 0; i < nlog; i++) printf(" %d", log_[i] < 0 ? -log_[i] + 100 : log_[i]);
    printf("\n");
    return 0;
}
