#include <cstdio>
template <class R> struct D { R r; explicit D(R x) : r(x) {} R count() const { return r; } };
template <class R> bool operator==(const D<R> &a, const D<R> &b) { return a.count() == b.count(); }
template <class R> D<R> operator+(const D<R> &a, const D<R> &b) { return D<R>(a.count() + b.count()); }
template <class Du> struct Pt {
    Du d;
    explicit Pt(Du x) : d(x) {}
    Du since() const { return d; }
};
template <class Du> bool sum(const Pt<Du> &a, const Pt<Du> &b, const Pt<Du> &c) { return a.since() + b.since() == c.since() + c.since(); }
int main() {
    Pt<D<long long> > a(D<long long>(5)), c(D<long long>(5));
    std::printf("%d\n", (int)sum(a, a, c));
    return 0;
}
