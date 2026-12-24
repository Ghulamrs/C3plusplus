// `f<N>()` and `f<int, N * 2>(x)` in a made body: the written values folded under the binding, the callee ranked over them.
extern "C" int printf(const char *, ...);

template <int N> int val() { return N * 3; }
template <int N, class T> T add(T t) { return static_cast<T>(t + N); }
template <class T, int N> T fill(T t) { T s = 0; for (int i = 0; i < N; i++) s = static_cast<T>(s + t); return s; }
template <bool B> int pick(int a, int b) { return B ? a : b; }

template <int N> int use(int x) {
    const int k = N + 2;
    return val<N>() + add<k>(x) * 10 + fill<int, N * 2>(x) + pick<(N > 3)>(1000, 2000);
}
template <class T> int sized(T t) { return val<sizeof(T)>() + static_cast<int>(add<1>(t)); }

int main() {
    printf("%d %d %d\n", use<2>(5), use<5>(1), use<-3>(4));
    printf("%d %d %d\n", sized('a'), sized(3), sized(2.5));
    return 0;
}
