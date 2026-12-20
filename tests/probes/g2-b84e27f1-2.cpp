#include <cstdio>
static int eqs, teqs;
struct Val { int v; };
template <class A, class B> struct Pr { A first; B second; };
template <class A, class B> bool operator==(const Pr<A, B> &x, const Pr<A, B> &y) { teqs++; return x.first == y.first && x.second == y.second; }
template <class A, class B> bool operator<(const Pr<A, B> &x, const Pr<A, B> &y) { return x.first < y.first || (!(y.first < x.first) && x.second < y.second); }
bool operator==(const Val &x, const Val &y) { eqs++; return x.v == y.v; }
bool operator<(const Val &x, const Val &y) { return x.v < y.v; }
template <class T> struct Iter {
    T *p;
    T &operator*() const { return *p; }
    T *operator->() const { return p; }
    Iter &operator++() { ++p; return *this; }
    bool operator!=(const Iter &o) const { return p != o.p; }
};
template <class T> struct CIter {
    const T *p;
    const T &operator*() const { return *p; }
    CIter &operator++() { ++p; return *this; }
    bool operator!=(const CIter &o) const { return p != o.p; }
};
template <class I, class J> bool rangeEq(I i, I e, J j) { for (; i != e; ++i, ++j) if (!(*i == *j)) return false; return true; }
template <class I, class J> int rangeLt(I i, I e, J j) { int n = 0; for (; i != e; ++i, ++j) n = n * 2 + (*i < *j); return n; }
template <class I> bool selfEq(I i) { return *i == *i && i->first == (*i).first; }
int main() {
    typedef Pr<int, Val> P;
    typedef Pr<P, long> Q;
    P a[3] = { { 1, { 1 } }, { 2, { 2 } }, { 3, { 3 } } }, b[3] = { { 1, { 1 } }, { 2, { 5 } }, { 3, { 0 } } };
    Q q[2] = { { { 1, { 1 } }, 7 }, { { 1, { 2 } }, 7 } };
    Iter<P> ia = { a }, ea = { a + 3 }, ib = { b };
    CIter<P> ca = { a }, cb = { b };
    Iter<Q> iq = { q }, eq = { q + 2 }, iq2 = { q };
    int r = rangeEq(ia, ea, ia) * 1000 + rangeEq(ia, ea, ib) * 100 + rangeEq(ia, ea, ca) * 10 + rangeEq(iq, eq, iq2);
    int l = rangeLt(ia, ea, ib) * 100 + rangeLt(ia, ea, cb) * 10 + rangeLt(a, a + 3, b);
    int se = selfEq(ia) * 10 + selfEq(iq);
    std::printf("%d %d %d e%d t%d\n", r, l, se, eqs, teqs);
    return 0;
}
