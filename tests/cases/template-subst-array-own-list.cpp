// A local array of the parameter's own type, its bound over the parameters, filled by a list of values of that type: `T a[N + 1] =
// { T(1), v }`, the elements the list leaves out zero under each binding.
extern "C" int printf(const char *, ...);

template <class T> int typed(T v) { const T a[sizeof(T) + 2] = { T(1), v }; return (int)(sizeof(a) / sizeof(a[0])) * 100 + (int)(a[0] + a[1] + a[sizeof(T) + 1]); }
template <class T, int N> int extent(const T (&)[N]) { return N; }
template <class T, int N> T last(const T (&a)[N]) { return a[N - 1]; }
template <class T> int walked(T v) { const T a[sizeof(T) + 2] = { T(1), v }; return extent(a) * 100 + (int)(a[0] + a[1] + last(a)); }
template <class T, int N> T sum(T v) { T a[N * 2] = { v, v, T(3) }; T s = T(); for (int i = 0; i < N * 2; i++) s = s + a[i]; return s; }

int main() {
    printf("%d %d %d\n", typed('\3'), typed(4), typed(2.5));
    printf("%d %d %d\n", walked('\3'), walked(4), walked(2.5));
    printf("%d %.2f %d\n", sum<int, 2>(5), sum<double, 3>(1.25), (int)sum<short, 4>(7));
    return 0;
}
