// `a + b == c + c` over operators a template deduces for: each `+` gives a class, and the `==` takes both results. Only a
// function's returned value takes such a result in a made body; this one replays by that name, and prints as the default mode.
#include <cstdio>

template <class R> struct D {
    R r;
    explicit D(R x) : r(x) {}
    R count() const { return r; }
};
template <class R> bool operator==(const D<R> &a, const D<R> &b) { return a.count() == b.count(); }
template <class R> D<R> operator+(const D<R> &a, const D<R> &b) { return D<R>(a.count() + b.count()); }

template <class Du> struct Pt {
    Du d;
    explicit Pt(Du x) : d(x) {}
    Du since() const { return d; }
};
template <class Du> bool sum(const Pt<Du> &a, const Pt<Du> &b, const Pt<Du> &c) { return a.since() + b.since() == c.since() + c.since(); }
template <class Du> Du both(const Pt<Du> &a, const Pt<Du> &b) { return a.since() + b.since(); }

int main() {
    Pt<D<long long> > a(D<long long>(5)), b(D<long long>(9)), c(D<long long>(7));
    std::printf("%d %d %lld\n", (int)sum(a, b, c), (int)sum(a, a, c), both(a, b).count());
    return 0;
}
