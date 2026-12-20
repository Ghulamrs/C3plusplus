#include <cstdio>
template <long long N, long long D = 1> struct R { static const long long num = N; static const long long den = D; };
template <class A, class B> struct Mul { struct inner { typedef R<A::num * B::num, A::den * B::den> type; }; };
template <class P> struct Du {
    template <class P2, long long K = Mul<P2, P>::inner::type::num> long long both() const { return K; }
};
int main() {
    Du<R<2, 5> > s;
    std::printf("%lld\n", s.both<R<3, 7> >());
    return 0;
}
