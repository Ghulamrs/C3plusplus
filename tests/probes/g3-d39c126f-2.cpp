#include <cstdio>
int ops = 0, cp = 0, gone = 0;
template <class R> struct Du { R r; explicit Du(R x) : r(x) {} R count() const { return r; } };
template <class R> Du<R> operator-(const Du<R> &a, const Du<R> &b) { ops++; return Du<R>(a.r - b.r); }
template <class R> Du<R> operator+(const Du<R> &a, const Du<R> &b) { ops++; return Du<R>(a.r + b.r); }
template <class R, class S> Du<R> operator*(const Du<R> &a, const S &s) { ops++; return Du<R>(a.r * s); }
template <class R> Du<R> operator-(const Du<R> &a) { return Du<R>(-a.r); }
struct Hv { int v; explicit Hv(int x) : v(x) {} Hv(const Hv &o) : v(o.v) { cp++; } ~Hv() { gone++; } int count() const { return v; } };
template <class T> Hv operator-(const T &a, const Hv &b) { ops += 100; return Hv(a.v - b.v); }
struct St { long long a, b, c; long long count() const { return a + b + c; } St operator-(const St &o) const { St r = { a - o.a, b - o.b, c - o.c }; return r; } static St zero() { St z = { 0, 0, 0 }; return z; } };
template <class D> struct Pt {
    D d;
    explicit Pt(D x) : d(x) {}
    D since() const { return d; }
    const D &ref() const { return d; }
};
template <class D> D operator-(const Pt<D> &a, const Pt<D> &b) { return a.since() - b.since(); }
template <class D> D operator+(const Pt<D> &a, const Pt<D> &b) { return a.since() + b.since(); }
template <class D> D refdiff(const Pt<D> &a, const Pt<D> &b) { return a.ref() - b.ref(); }
template <class D> D mixed(const Pt<D> &a, const Pt<D> &b) { return a.since() - b.ref(); }
template <class D> D three(const Pt<D> &a, const Pt<D> &b) { return a.since() - b.since() - b.since(); }
template <class D> D scaled(const Pt<D> &a, int k) { return a.since() * k; }
template <class D> D negd(const Pt<D> &a) { return -a.since(); }
template <class D> D local(const Pt<D> &a, const Pt<D> &b) { D x = a.since() - b.since(); return x; }
int main() {
    Pt<Du<long long> > a(Du<long long>(5000)), b(Du<long long>(1500)); Pt<Du<double> > x(Du<double>(2.5)), y(Du<double>(0.75));
    St s1 = { 10, 20, 30 }, s2 = { 1, 2, 3 }; Pt<St> p1(s1), p2(s2);
    long long r0 = (a - b).count(), r1 = (a + b).count(), r2 = refdiff(a, b).count(), r3 = mixed(a, b).count(), r4 = three(a, b).count(), r5 = scaled(a, 3).count(), r6 = negd(b).count(), r7 = local(a, b).count();
    double d0 = (x - y).count(), d1 = three(x, y).count(), d2 = scaled(x, 4).count();
    long long r8 = (p1 - p2).count(), r9 = three(p1, p2).count(); int r10;
    { Pt<Hv> h1(Hv(9)), h2(Hv(4)); r10 = (h1 - h2).count() * 10 + three(h1, h2).count(); }
    std::printf("%lld %lld %lld %lld %lld %lld %lld %lld %g %g %g %lld %lld %d\n", r0, r1, r2, r3, r4, r5, r6, r7, d0, d1, d2, r8, r9, r10);
    std::printf("%d %d\n", ops, gone - cp);
    return 0;
}
