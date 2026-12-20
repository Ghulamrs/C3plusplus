#include <cstdio>
template <long long N, long long D = 1> struct R { static const long long num = N; static const long long den = D; };
template <class A, class B> struct Div { typedef R<A::num * B::den, A::den * B::num> type; };
template <class Rep, class P> struct Du {
    Rep r;
    explicit Du(const Rep &x) : r(x) {}
    template <class P2> long long scale(const Du<Rep, P2> &d, long long k = Div<P2, P>::type::num) const { return d.r * k; }
};
int main() {
    Du<long long, R<1, 1000> > ms(2500); Du<long long, R<60> > mins(3);
    std::printf("%lld\n", ms.scale(mins));
    return 0;
}
