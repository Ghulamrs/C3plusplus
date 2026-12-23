// A member template's signature computing with its class's `size_t` parameter, folded from the read: `N + K`, a size, and
// `N - K` below zero, which wraps as an unsigned value does (`N - K > 0` is true at 2 and 5) and is no negative int.
#include <cstdio>
typedef decltype(sizeof 0) size_t;
template <size_t N> struct V {
    char v[N];
    template <size_t K> V<N + K> join(const V<K> &) const { V<N + K> r = V<N + K>(); return r; }
    template <class T> V<N * sizeof(T)> times(T) const { V<N * sizeof(T)> r = V<N * sizeof(T)>(); return r; }
    template <size_t K> V<(N - K > 0 && 0 < 1 ? 1 : 2)> wraps(const V<K> &) const { V<(N - K > 0 && 0 < 1 ? 1 : 2)> r = V<(N - K > 0 && 0 < 1 ? 1 : 2)>(); return r; }
    template <size_t K> V<(N > K && 0 < 1 ? N - K : K - N)> gap(const V<K> &) const { V<(N > K && 0 < 1 ? N - K : K - N)> r = V<(N > K && 0 < 1 ? N - K : K - N)>(); return r; }
};
template <int B> struct I { char c; };
template <int A> struct W {
    template <int B> V<(A - B > 0 && 0 < 1 ? 1 : 2)> below(const I<B> &) const { return V<(A - B > 0 && 0 < 1 ? 1 : 2)>(); }
};
template <size_t N, size_t K> V<(N - K > 0 && 0 < 1 ? 1 : 2)> wraps(const V<N> &, const V<K> &) { return V<(N - K > 0 && 0 < 1 ? 1 : 2)>(); }
template <class T> int size(const T &t) { return (int)sizeof(t); }
int main() {
    V<2> a = V<2>();
    V<5> b = V<5>();
    std::printf("join %d %d\n", size(a.join(b)), size(b.join(b)));
    std::printf("times %d %d\n", size(a.times('x')), size(b.times(1)));
    std::printf("wraps %d %d\n", size(a.wraps(b)), size(b.wraps(a)));
    std::printf("gap %d %d\n", size(a.gap(b)), size(b.gap(a)));
    std::printf("below %d %d\n", size(W<2>().below(I<5>())), size(W<7>().below(I<5>())));
    std::printf("free %d %d\n", size(wraps(a, b)), size(wraps(b, a)));
}
