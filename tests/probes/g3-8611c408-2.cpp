#include <cstdio>
int cmp = 0, cp = 0, gone = 0;
template <class R> struct D { R r; explicit D(R x) : r(x) {} R count() const { return r; } };
template <class R> bool operator==(const D<R> &a, const D<R> &b) { cmp++; return a.count() == b.count(); }
template <class R> bool operator!=(const D<R> &a, const D<R> &b) { return !(a == b); }
template <class R> bool operator<(const D<R> &a, const D<R> &b) { cmp++; return a.count() < b.count(); }
template <class R, class S> bool operator>(const D<R> &a, const D<S> &b) { cmp++; return a.count() > b.count(); }
template <class R> D<R> operator+(const D<R> &a, const D<R> &b) { return D<R>(a.count() + b.count()); }
struct H { int v; explicit H(int x) : v(x) {} H(const H &o) : v(o.v) { cp++; } ~H() { gone++; } };
template <class T> bool operator==(const T &a, const H &b) { cmp += 100; return a.v == b.v; }
bool operator<(const H &a, const H &b) { return a.v < b.v; }
template <class Du> struct Pt {
    Du d; H h;
    explicit Pt(Du x) : d(x), h((int)x.count()) {}
    Du since() const { return d; }
    const Du &ref() const { return d; }
    H tag() const { return h; }
};
template <class Du> bool operator==(const Pt<Du> &a, const Pt<Du> &b) { return a.since() == b.since(); }
template <class Du> bool operator!=(const Pt<Du> &a, const Pt<Du> &b) { return a.since() != b.since(); }
template <class Du> bool operator<(const Pt<Du> &a, const Pt<Du> &b) { return a.since() < b.since(); }
template <class Du, class Dv> bool operator>(const Pt<Du> &a, const Pt<Dv> &b) { return a.since() > b.since(); }
template <class Du> bool mixed(const Pt<Du> &a, const Pt<Du> &b) { return a.since() == b.ref() && a.ref() == b.since() && a.ref() == b.ref(); }
template <class Du> bool obj(const Pt<Du> &a, const Du &o) { return a.since() == o || o < a.since(); }
template <class Du> bool tags(const Pt<Du> &a, const Pt<Du> &b) { return a.tag() == b.tag() || a.tag() < b.tag(); }
template <class Du> bool sum(const Pt<Du> &a, const Pt<Du> &b, const Pt<Du> &c) { return a.since() + b.since() == c.since() + c.since(); }
int main() {
    Pt<D<long long> > a(D<long long>(5)), b(D<long long>(7)), c(D<long long>(5)); Pt<D<double> > x(D<double>(6.5)), y(D<double>(2.5));
    int r0 = a == c, r1 = a == b, r2 = a != b, r3 = a < b, r4 = b < a, r5 = x > a, r6 = a > y, r7 = mixed(a, c), r8 = obj(a, D<long long>(9)), r9 = tags(a, b), r10 = tags(b, a), r11 = sum(a, a, c), r12 = x == x;
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d %d\n", r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12);
    std::printf("%d %d\n", cmp, cp - gone);
    return 0;
}
