// What an enumerator converts to: its own enumeration, a number, a template argument of either - and a pointer never.
extern "C" int printf(const char *, ...);
enum E { a, b = 2 }; enum F : unsigned char { p, q = 3 }; enum class G { g = 4 };
static const F s = q; const E t = b; E arr[3] = { a, b }; F two = s; G sc = G::g; int *n = 0; unsigned char uc = b; double dd = b; bool bb = b;
struct S { E e; F f; int i; int *p; }; S agg = { b, q, b, 0 };
template <F V> struct Of { static const int v = V; static const F w = V; }; template <F V> const F Of<V>::w;
template <class T, T V> struct C { static const T value = V; }; template <class T, T V> const T C<T, V>::value;
template <int N = b> struct D { static const int v = N; enum { k = N }; static E e; }; template <int N> E D<N>::e = b;
template <class T> struct M { enum K { x = 1, y = 2 }; static K k; static int i; static K l[2]; T z[y]; }; template <class T> typename M<T>::K M<T>::k = y;
template <class T> int M<T>::i = y; template <class T> typename M<T>::K M<T>::l[2] = { x, y };
template <G V> struct Sc { static const int v = (int)V; }; template <G V> int fn() { return Sc<V>::v; }
template <bool B> int flag() { return B; } template <F... V> struct L { static const int n = sizeof...(V); };
int over(int) { return 1; } int over(int *) { return 2; } int over2(E) { return 3; } int over2(int) { return 4; }
struct Q { static const E e = b; static const int i = b; int f; Q() : f(e) { } }; const E Q::e;
constexpr E ce() { return b; } constexpr E cv = ce(); constexpr F cs = static_cast<F>(1);
enum { un = 2 }; int z[un]; int zz[b];
int main() {
    static E l = b; static F lf = s; S ls = { a, p, a, 0 }; Q qq;
    printf("%d %d %d %d %d %d %d\n", s, t, arr[1], two, (int)sc, uc, (int)dd + bb);
    printf("%d %d %d %d %d\n", agg.e, agg.f, agg.i, agg.p == 0, n == 0);
    printf("%d %d %d %d %d %d\n", Of<q>::v, Of<s>::v, C<F, q>::value, C<int, b>::value, D<>::v, D<>::e);
    printf("%d %d %d %d %d\n", M<int>::k, M<int>::i, M<int>::l[1], Sc<G::g>::v, fn<G::g>());
    printf("%d %d %d %d %d\n", flag<true>(), L<p, q>::n, over(a), over(0), over2(a));
    printf("%d %d %d %d %d %d\n", qq.f, cv, cs, l, lf, ls.p == 0);
    printf("%d %d\n", (int)(sizeof z / sizeof(int)), (int)(sizeof zz / sizeof(int)));
    return 0;
}
