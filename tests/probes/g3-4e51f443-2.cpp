#include <cstdio>
int cp = 0, dt = 0;
template <class R, int N> struct Dur;
template <class To, class R, int N> To dcast(const Dur<R, N> &d) { return To(static_cast<long long>(d.count()) * N); }
template <class To, class R, int N> To dcast2(const Dur<R, N> &d, int add) { return To(static_cast<long long>(d.count()) * N + add); }
template <class R, int N> struct Dur {
    R r;
    explicit Dur(R x) : r(x) {}
    R count() const { return r; }
    Dur plus(R k) const { return Dur(r + k); }
    template <class R2, int N2> Dur(const Dur<R2, N2> &d) : r(dcast<Dur<long long, 1> >(d).count() / N + dcast<Dur<long long, 1> >(d).plus(0).count() * 0 + dcast2<Dur<long long, 1> >(d, N).count() / N - 1) {}
};
struct Heavy {
    long long v;
    explicit Heavy(long long x) : v(x) {}
    Heavy(const Heavy &o) : v(o.v) { cp++; }
    ~Heavy() { dt++; }
    long long count() const { return v; }
};
template <class To, class R, int N> long long viaHeavy(const Dur<R, N> &d) { return dcast<To>(d).count(); }
template <class To, class R, int N> long long viaRef(const Dur<R, N> &d) { const To &t = dcast<To>(d); return t.count() + dcast<To>(d).plus(1).plus(2).count(); }
int main() {
    Dur<long long, 1000> k(3);
    Dur<int, 1> u = k; Dur<long long, 10> t = k; Dur<double, 100> dd = k; Dur<short, 1000> same = k;
    long long hv = viaHeavy<Heavy>(k) + viaHeavy<Dur<long long, 1> >(t), rf = viaRef<Dur<int, 1> >(k);
    std::printf("%d %lld %g %d %lld %lld %d %d\n", u.count(), t.count(), dd.count(), (int)same.count(), hv, rf, cp, dt);
    return 0;
}
