#include <cstdio>
struct K { enum { num = 3, den = 4 }; static const int big = 1 << 20; static const long long wide = 1LL << 40; static const unsigned char small = 200; static const bool yes = true; };
struct L { enum { num = 10, den = 1 }; static const int big = -5; static const long long wide = -(1LL << 35); static const unsigned char small = 7; static const bool yes = false; };
template <class T> struct Val {
    T v;
    explicit Val(const T &x) : v(x) {}
    Val(const T &x, const T &y) : v(x * y) {}
    T get() const { return v; }
};
template <class To, class R> To conv(R x) { return To(static_cast<long long>(x)); }
template <class To, class R, class Q> To scale(R x) { return To(static_cast<long long>(x) * Q::num / Q::den); }
template <class To, class R, class Q> To wide(R x) { return To(x * Q::wide + Q::big); }
template <class To, class R, class Q> To small(R x) { return To(Q::yes ? x + Q::small : x - Q::small); }
template <class To, class R> To pair(R x, R y) { return To(static_cast<double>(x), static_cast<double>(y)); }
template <class To, class R> To lit(R) { return To(42); }
template <class To, class R> To nested(R x) { return To(To(To(static_cast<long long>(x)).get() + 1).get() * 2); }
template <class To, class R> To cond(R x) { if (x > 0) return To(static_cast<long long>(x)); return To(static_cast<long long>(-x) * 3); }
template <class To, class R> To viaLocal(R x) { long long t = static_cast<long long>(x) + 1; return To(t); }
template <class To, class R> const To cq(R x) { return To(static_cast<long long>(x)); }
int main() {
    long long a = conv<Val<long long>, double>(3e10).get(), b = scale<Val<long long>, int, K>(100).get(), c = scale<Val<long long>, double, L>(2.9).get();
    long long d = wide<Val<long long>, long long, K>(3).get(), e = wide<Val<long long>, long long, L>(3).get(), f = small<Val<long long>, long long, K>(1000).get(), g = small<Val<long long>, long long, L>(1000).get();
    double h = pair<Val<double>, int>(3, 4).get(); int i = lit<Val<int>, char>('x').get(); long long j = nested<Val<long long>, float>(2.5f).get();
    long long k = cond<Val<long long>, double>(-4.5).get() + cond<Val<long long>, int>(9).get(), l = viaLocal<Val<long long>, short>(9).get(), m = cq<Val<long long>, unsigned>(4000000000u).get();
    std::printf("%lld %lld %lld %lld %lld %lld %lld %.1f %d %lld %lld %lld %lld\n", a, b, c, d, e, f, g, h, i, j, k, l, m);
    return 0;
}
