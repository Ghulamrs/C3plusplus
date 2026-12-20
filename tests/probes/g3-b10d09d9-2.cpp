#include <cstdio>
int cp = 0, tp = 0, mv = 0;
struct K { int v; K(int x) : v(x) {} K(const K &o) : v(o.v) { cp++; } };
struct M { int v; M(int x) : v(x) {} M(const M &o) : v(o.v + 1) { cp++; } M(M &&o) : v(o.v + 100) { mv++; } };
template <class A, class B> struct Pr {
    A first; B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) { tp++; }
    template <class U, class V> Pr(U &&u, V &&v) : first(static_cast<U &&>(u)), second(static_cast<V &&>(v)) { tp += 10; }
};
struct Any { int v; template <class T> Any(const T &t) : v(t.v + 1000) { tp += 100; } Any(const Any &o) : v(o.v) { cp++; } };
template <class A, class B> struct Hold {
    A first; B second;
    Hold(const Pr<A, B> &p) : first(p.first), second(p.second) {}
    Hold(const Hold &o, int) : first(o.first), second(o.second) {}
    Hold(Pr<A, B> &p, char) : first(p.first), second(p.second) {}
};
int main() {
    const K k(1); const M m(2); K nk(3); M nm(4);
    Pr<K, M> a(k, m);
    Pr<const K, M> b(a);
    Pr<K, M> c(nk, nm);
    Hold<K, M> h(a); Hold<K, M> h2(h, 0); Hold<K, M> h3(c, 'x');
    Pr<Pr<K, M>, K> pp(a, k); Hold<Pr<K, M>, K> hp(pp);
    Any any(k); Pr<Any, Any> pa(any, any); Hold<Any, Any> ha(pa); Hold<Any, Any> ha2(ha, 1);
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d %d\n", a.first.v, a.second.v, b.second.v, c.first.v, c.second.v, h.second.v, h2.second.v, h3.second.v, hp.first.second.v, ha.first.v, ha2.second.v, cp, tp + mv);
    return 0;
}
