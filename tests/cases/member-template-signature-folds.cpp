// A member template's `V<..>` over both layers, its value folded in the parameters' own types: sizes, shifts, `size_t` wrapping.
extern "C" int printf(const char *, ...);
typedef decltype(sizeof 0) size_t;

template <size_t N> struct V {
    char v[N];
    int size() const { return static_cast<int>(N); }
    template <class T> V<N + sizeof(T)> grow(const T &) const { V<N + sizeof(T)> r = V<N + sizeof(T)>(); r.v[N] = 5; return r; }
    template <size_t K> V<(N << K) | 1> odd() const { V<(N << K) | 1> r = V<(N << K) | 1>(); return r; }
    template <size_t K> V<(N - K > 2 ? 3 : 4)> wrapped() const { V<(N - K > 2 ? 3 : 4)> r = V<(N - K > 2 ? 3 : 4)>(); return r; }
    template <int K> V<(K < 0 || !(K > 3)) + 1> logic() const { return V<(K < 0 || !(K > 3)) + 1>(); }
};
template <int N> struct I {
    template <int K> V<(N - K > 2 ? 3 : 4)> below() const { V<(N - K > 2 ? 3 : 4)> r = V<(N - K > 2 ? 3 : 4)>(); return r; }
};
struct Pair { int a, b; };

int main() {
    V<2> a = V<2>();
    V<5> b = V<5>();
    Pair p = { 1, 2 };
    printf("%d %d %d\n", a.grow('x').size(), b.grow(p).size(), a.grow(1.5).v[2]);
    printf("%d %d\n", a.odd<1>().size(), b.odd<2>().size());
    printf("%d %d %d\n", a.wrapped<5>().size(), b.wrapped<1>().size(), b.wrapped<4>().size());
    printf("%d %d %d\n", a.logic<-1>().size(), a.logic<2>().size(), a.logic<9>().size());
    printf("%d %d\n", I<2>().below<5>().size(), I<9>().below<5>().size());
    return 0;
}
