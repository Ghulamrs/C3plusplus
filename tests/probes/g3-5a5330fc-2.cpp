#include <cstdio>
int made = 0, cp = 0, gone = 0;
template <int N, int D> struct Ratio { static const long long num = N; static const long long den = D; };
template <class R, class P> struct Dur {
    typedef R rep; typedef P period;
    R r;
    explicit Dur(const R &x) : r(x) {}
    R count() const { return r; }
};
struct Tracked { typedef long long rep; typedef Ratio<1, 1> period; long long r; explicit Tracked(const long long &x) : r(x) { made++; } Tracked(const Tracked &o) : r(o.r) { cp++; } ~Tracked() { gone++; } long long count() const { return r; } };
struct ByVal { typedef int rep; typedef Ratio<1, 1> period; int r; ByVal(int x) : r(x + 1) {} int count() const { return r; } };
struct Two { typedef double rep; typedef Ratio<1, 1000> period; double r; int tag; explicit Two(const double &x, int t = 7) : r(x), tag(t) {} double count() const { return r * tag; } };
template <class To, class R, class P> To cast(const Dur<R, P> &d) {
    typedef typename To::rep rep; typedef typename To::period tp;
    return To(static_cast<rep>(static_cast<long long>(d.count()) * P::num * tp::den / (P::den * tp::num)));
}
template <class To, class R, class P> To castF(const Dur<R, P> &d) {
    typedef typename To::rep rep; typedef typename To::period tp;
    return To(static_cast<rep>(static_cast<long double>(d.count()) * P::num * tp::den / P::den / tp::num));
}
template <class To, class R, class P> To castPlain(const Dur<R, P> &d) { return To(d.count()); }
template <class To, class R, class P> To castTwo(const Dur<R, P> &d, int t) { return To(static_cast<typename To::rep>(d.count()), t); }
int main() {
    Dur<long long, Ratio<1, 1000> > ms(2500); Dur<int, Ratio<60, 1> > mins(3); Dur<double, Ratio<1, 1> > fs(1.75);
    long long a = cast<Dur<long long, Ratio<1, 1> > >(ms).count(), b = cast<Dur<int, Ratio<1, 1> > >(mins).count(), c = cast<Dur<long long, Ratio<1, 1000000> > >(mins).count();
    double d = castF<Dur<double, Ratio<1, 1> > >(ms).count(), e = castF<Dur<float, Ratio<60, 1> > >(ms).count(), f = castF<Dur<double, Ratio<1, 1000> > >(fs).count();
    long long g = cast<Tracked>(ms).count(), h = castPlain<Tracked>(mins).count(); int i = cast<ByVal>(mins).count(), j = castPlain<ByVal>(fs).count();
    double k = castF<Two>(fs).count(), l = castTwo<Two>(mins, 2).count(); short m = cast<Dur<short, Ratio<1, 1000> > >(mins).count();
    unsigned char n = cast<Dur<unsigned char, Ratio<1, 1> > >(ms).count() + castPlain<Dur<unsigned char, Ratio<1, 1> > >(mins).count();
    std::printf("%lld %lld %lld %.3f %.5f %.1f %lld %lld %d %d %.1f %.1f %d %d\n", a, b, c, d, e, f, g, h, i, j, k, l, (int)m, (int)n);
    std::printf("%d %d %d\n", made, gone - cp, gone > 0);
    return 0;
}
