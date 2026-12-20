#include <cstdio>
#include <type_traits>
template <long long N, long long D = 1> struct R { static const long long num = N; static const long long den = D; typedef R type; };
template <class A, class B> struct Div { typedef R<A::num * B::den, A::den * B::num> type; };
template <class A, class B> struct Mul { struct inner { typedef R<A::num * B::num, A::den * B::den> type; }; };
template <class Rep, class P> struct Du {
    Rep r;
    Du() : r() {}
    explicit Du(const Rep &x) : r(x) {}
    template <class Rep2, class P2, class = typename std::enable_if<Div<P2, P>::type::num % Div<P2, P>::type::den == 0>::type>
    Du(const Du<Rep2, P2> &d) : r(static_cast<Rep>(d.r * (Div<P2, P>::type::num / Div<P2, P>::type::den))) {}
    template <class P2, long long K = Div<P2, P>::type::num> long long scale(const Du<Rep, P2> &d) const { return d.r * K; }
    template <class P2, long long K = Div<P2, P>::type::den> long long both() const { return K * 1000; }
    long long self(long long k = P::den + P::num) const { return k; }
};
template <class P, long long K = Div<P, R<1, 10> >::type::num> struct Fixed { long long get() const { return K; } };
template <class P, class Q = Div<P, P> > struct Half { long long num() const { return Q::type::num; } long long den() const { return Q::type::den; } };
template <class P, long long K = Div<P, R<1, 4> >::type::num> long long viaFn(long long k = K) { return k; }
int main() {
    Du<long long, R<1, 1000> > ms(2500); Du<long long, R<60> > mins(3); Du<int, R<3600> > hrs(2);
    Du<long long, R<1> > s = mins; Du<long long, R<1, 1000> > m2 = mins; Du<double, R<1, 1000000> > us = ms; Du<long long, R<60> > hm = hrs; Du<long long, R<1, 1000> > hms = hrs;
    Fixed<R<3> > f; Fixed<R<1, 2> > f2; Half<R<6> > hf; Half<R<1, 3> > hf2;
    std::printf("%lld %lld %g %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %d\n", s.r, m2.r, us.r, hm.r, hms.r, ms.scale(mins), s.both<R<3, 7> >(), mins.self(), f.get(), f2.get(), hf.num(), hf.den(), hf2.den(), viaFn<R<5> >(), viaFn<R<1, 2> >(9),
        (int)std::is_convertible<Du<long long, R<1, 1000> >, Du<long long, R<1> > >::value);
    return 0;
}
