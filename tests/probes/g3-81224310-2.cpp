#include <cstdio>
int lt = 0, conv = 0;
struct W { int v; W(int x) : v(x) {} };
bool operator<(const W &a, const W &b) { lt++; return a.v < b.v; }
template <class A, class B> struct Pr {
    A first; B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) { conv++; }
};
template <class A, class B> bool operator<(const Pr<A, B> &a, const Pr<A, B> &b) { return a.first < b.first || (!(b.first < a.first) && a.second < b.second); }
template <class A, class B> bool operator==(const Pr<A, B> &a, const Pr<A, B> &b) { return !(a < b) && !(b < a); }
template <class A, class B, class C> struct Tri {
    Pr<A, B> ab; Pr<B, C> bc; Pr<Pr<A, B>, Pr<B, C> > all;
    Tri(const A &a, const B &b, const C &c) : ab(a, b), bc(b, c), all(ab, bc) {}
    bool less(const Tri &o) const { return all < o.all; }
    bool parts(const Tri &o) const { return ab < o.ab || bc < o.bc; }
    bool same(const Tri &o) const { return all == o.all; }
};
int main() {
    Tri<int, W, long> a(1, W(2), 3L), b(1, W(2), 4L), c(1, W(3), 0L);
    Tri<Pr<int, int>, Pr<W, char>, double> d(Pr<int, int>(1, 1), Pr<W, char>(W(5), 'a'), 0.5), e(Pr<int, int>(1, 1), Pr<W, char>(W(5), 'b'), 0.25);
    Pr<Pr<long, long>, Pr<W, W> > p(Pr<long, long>(1, 2), Pr<W, W>(W(3), W(4))), q(Pr<long, long>(1, 2), Pr<W, W>(W(3), W(5)));
    std::printf("%d%d%d%d %d%d %d%d %d%d %d%d %d%d\n", a.less(b), b.less(a), a.less(c), c.less(a), a.parts(b), b.parts(a), a.same(a), a.same(b), d.less(e), e.less(d), d.same(d), d.parts(e), p < q, q < p);
    std::printf("%d %d\n", lt, conv);
    return 0;
}
