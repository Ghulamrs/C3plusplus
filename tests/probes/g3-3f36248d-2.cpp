#include <cstdio>
#include <utility>
int deduced = 0, cp = 0, mv = 0, gone = 0;
struct V { int v; V(int x = 0) : v(x) {} V(const V &o) : v(o.v + 100) { cp++; } V(V &&o) : v(o.v + 1000) { mv++; } ~V() { gone++; } };
template <class A, class B> struct Pr { A first; B second; Pr(const A &a, const B &b) : first(a), second(b) {} };
template <class A, class B> Pr<A, B> mk(A a, B b) { deduced++; return Pr<A, B>(a, b); }
template <class T> const T &big(const T &a, const T &b) { deduced += 10; return a < b ? b : a; }
template <class T> T twice(T t) { deduced += 100; return t + t; }
template <class T, class U> long long wide(T t, U u) { deduced += 1000; return (long long)t * u; }
template <class T> int sz(const T &) { return (int)sizeof(T); }
template <class T> V wrap(const T &t) { return V((int)t); }
int freeFn(int a) { return a + 1; }
struct Sink { long long total; int n; void add(long long v) { total += v; n++; } void addP(const Pr<int, long> &p) { total += p.first + p.second; n++; } void addV(V v) { total += v.v; n++; } void addPV(const Pr<int, V> &p) { total += p.first * 10000 + p.second.v; n++; } };
struct Table {
    int base; long scale; V held;
    template <class R> void run(const R &r, Sink &s) const {
        s.add(big(base, freeFn(base)));
        s.add(twice(base > 2 ? base : 2));
        s.add(wide(freeFn(base), scale));
        s.addP(mk(freeFn(base), base > 0 ? scale : 0L));
        s.add(sz(mk('a', 2.5)) + sz(base ? 1LL : 2LL));
        s.addV(wrap(base > 0 ? scale : 3L));
        s.addPV(mk(base, base > 100 ? V(1) : V(held.v)));
        s.add(big(twice(base), twice(freeFn(base))) + r.k);
    }
};
struct K { int k; };
int main() {
    long long total; int n, alive;
    { Table t; t.base = 3; t.scale = 7; t.held.v = 5; Sink s = { 0, 0 }; K k = { 1000000 }; t.run(k, s); total = s.total; n = s.n; }
    alive = gone - cp - mv;
    std::printf("%lld %d %d %d\n", total % 100000000, n, deduced, alive);
    return 0;
}
