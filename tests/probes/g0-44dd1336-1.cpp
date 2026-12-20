#include <cstdio>
#include <functional>
#include <utility>
int copies = 0, moves = 0;
struct K { int v; K(int x) : v(x) {} K(const K &o) : v(o.v) { copies++; } K(K &&o) : v(o.v) { moves++; o.v = -9; } };
struct P { int a, b; };
struct Ov {
    int operator()(K &k) const { return ++k.v; }
    int operator()(const K &k) const { return k.v + 100; }
    int operator()(K &&k) const { int r = k.v + 200; k.v = 0; return r; }
    int operator()(P &p, const P &q) const { p.a += q.a; return p.a + q.b; }
    int operator()(K &k, K &&m, const K &c, int n) const { return k.v + m.v * 10 + c.v * 100 + n * 1000; }
};
struct Sink { int operator()(K k) const { return k.v + 300; } };
struct Base { int b; }; struct Der : Base { int d; };
struct TakesBase { int operator()(Base &b) const { return ++b.b; } int operator()(const Base &b) const { return b.b + 50; } };
template <class F, class... A> int relay(const F &f, A &&...a) { return f(std::forward<A>(a)...); }
template <class F, class... A> int twice(const F &f, A &&...a) { return relay(f, std::forward<A>(a)...) + relay(f, a...); }
template <class F, class A> int noForward(const F &f, A &&a) { return f(a); }
int main() {
    K k(4); const K c(5); P p = {1, 2}; const P q = {10, 20}; Der d; d.b = 7; d.d = 8; const Der cd = d;
    int r1 = relay(Ov(), k), r2 = relay(Ov(), c), r3 = relay(Ov(), K(6)), r4 = relay(Ov(), std::move(k));
    int r5 = relay(Ov(), p, q), r6 = relay(Ov(), p, p), r7 = relay(Ov(), k, K(2), c, 3);
    int r8 = relay(Sink(), c), r9 = relay(Sink(), K(8)), r10 = relay(TakesBase(), d), r11 = relay(TakesBase(), cd), r12 = relay(TakesBase(), Der(d));
    printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12);
    int t1 = twice(Ov(), k), t2 = twice(Ov(), c), t3 = twice(Ov(), K(1)), t4 = noForward(Ov(), K(3)), t5 = noForward(Ov(), k);
    printf("%d %d %d %d %d %d %d %d %d\n", t1, t2, t3, t4, t5, k.v, p.a, d.b, copies);
    std::function<void(K &)> g = [](K &x) { x.v += 10; };
    std::function<int(const K &)> h = [](const K &x) { return x.v + 1; };
    std::function<int(K &&)> m = [](K &&x) { int r = x.v; x.v = 77; return r; };
    g(k); int h1 = h(k), h2 = h(K(40)), m1 = m(std::move(k));
    printf("%d %d %d %d\n", h1, h2, m1, k.v);
    return 0;
}
