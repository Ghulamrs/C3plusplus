#include <cstdio>
template <long long N, long long D = 1> struct R { static const long long num = N; static const long long den = D; };
template <class A, class B> struct Div { typedef R<A::num * B::den, A::den * B::num> type; };
template <class P, class Q = typename Div<P, R<2> >::type> struct Half { long long num() const { return Q::num; } long long den() const { return Q::den; } };
int main() {
    Half<R<6> > hf; Half<R<1, 3> > hf2;
    std::printf("%lld %lld %lld\n", hf.num(), hf.den(), hf2.den());
    return 0;
}
