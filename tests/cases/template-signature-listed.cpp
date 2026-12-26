// cx-m87cb: the signature a written argument list asks for, made from the template's declaration under the arguments: what the
// list's types adjust, collapse, expand and drop, and what an explicit specialization matches among overloads.
extern "C" int printf(const char *, ...);

template <bool B, class T = void> struct EnableIf {};
template <class T> struct EnableIf<true, T> { typedef T type; };
template <class T> struct IsSmall { static const bool value = sizeof(T) < 4; };
template <class T> struct Holder {
    typedef T value_type;
    T held;
    explicit Holder(T v) : held(v) {}
    T get() const { return held; }
};
template <class T> struct Other { T held; explicit Other(T v) : held(v) {} T get() const { return held; } };

template <class T> T plus(T a, T b = T(3)) { return a + b; }
template <class T, int N = 5> int filled(T v = T(2), int more = N) { return static_cast<int>(v) + more; }
template <class T> static inline T quiet(T v) noexcept { return v; }
template <class T, class U> auto sum(T t, U u) -> decltype(t + u) { return t + u; }
template <class T> auto got(const T &t) -> decltype(t.get()) { return t.get(); }
template <class... Ts> int sizes(Ts... vs) { int all[] = { 0, static_cast<int>(sizeof(vs))... }; int s = 0; for (int v : all) s = s * 10 + v; return s; }
template <int... Ns> int digits() { int all[] = { 0, Ns... }; int s = 0; for (int v : all) s = s * 10 + v; return s; }
template <class T, int N> int length(T (&a)[N]) { return N * 10 + static_cast<int>(a[N - 1]); }
template <class T> int first(T a) { return a[0]; }
template <class T> int through(T f, int v) { return f(v); }
template <class T> int refers(T &&t) { t = t + 1; return t; }
template <class T> int fixed(const T v) { return v + 1; }
template <class T> const char *size(typename EnableIf<IsSmall<T>::value, T>::type) { return "small"; }
template <class T> const char *size(typename EnableIf<!IsSmall<T>::value, T>::type) { return "large"; }
template <class T> int inner(typename T::value_type v) { return v + 1; }
template <class T> int inner(T *) { return 100; }
template <template <class> class C, class T> int wrapped(T v) { return C<T>(v).get(); }
template <class T> Holder<T> held(T v) { return Holder<T>(v); }
template <class T> int unwrapped(const Holder<Holder<T> > &h) { return h.get().get(); }
template <class T> int member(int T::*p, const T &t) { return t.*p; }
template <class T> void nothing(T *p) { *p = 9; }
namespace geo {
struct Unit { int n; };
template <class T> int measured(T, Unit u) { return static_cast<int>(sizeof(T)) + u.n; }
}

template <class T> int which(T) { return 1; }
template <class T> int which(T *) { return 2; }
template <class T> int which(const Holder<T> &) { return 3; }
template <> int which<int>(int v) { return 40 + v; }
template <> int which(char *) { return 50; }
template <> int which<long>(const Holder<long> &) { return 60; }
template <class T> typename EnableIf<IsSmall<T>::value, int>::type chosen(T) { return 1; }
template <class T> typename EnableIf<!IsSmall<T>::value, int>::type chosen(T) { return 2; }
template <> int chosen<double>(double) { return 7; }

struct Point { int x, y; };
int triple(int v) { return v * 3; }

int main() {
    printf("%d %d %d\n", plus<int>(4), plus<int>(4, 5), static_cast<int>(plus<double>(1.5)));
    printf("%d %d %d\n", filled<int>(), filled<char, 7>(), filled<int, 1>(6));
    printf("%d\n", quiet<int>(8));
    printf("%d %d\n", static_cast<int>(sizeof(sum<char, double>('a', 1.0))), sum<int, int>(2, 3));
    printf("%d\n", got<Holder<int> >(Holder<int>(12)));
    printf("%d %d %d\n", sizes<>(), sizes<char, int>('a', 2), sizes<char, short, int>('a', 1, 2));
    printf("%d %d\n", digits<>(), digits<4, 5, 6>());
    int a[3] = { 7, 8, 9 };
    printf("%d %d\n", length<int, 3>(a), first<int *>(a));
    printf("%d %d\n", through<int (*)(int)>(triple, 5), through<int(int)>(triple, 6));
    int n = 1;
    printf("%d", refers<int &>(n));
    printf(" %d", n);
    printf(" %d\n", refers<int>(5));
    printf("%d %d\n", fixed<int>(3), fixed<const int>(4));
    printf("%s %s\n", size<char>('a'), size<int>(1));
    printf("%d %d\n", inner<Holder<int> >(5), inner<int>(&n));
    printf("%d %d\n", wrapped<Holder, int>(21), wrapped<Other>(22));
    printf("%d %d\n", held<short>(6).get(), unwrapped<int>(Holder<Holder<int> >(Holder<int>(23))));
    Point p = { 31, 32 };
    printf("%d %d\n", member<Point>(&Point::x, p), member<Point>(&Point::y, p));
    nothing<int>(&n);
    geo::Unit u = { 5 };
    printf("%d %d\n", n, geo::measured<char>('a', u));
    char c = 'c';
    printf("%d %d %d %d %d\n", which<int>(2), which('x'), which(&c), which(Holder<long>(1L)), which(&n));
    printf("%d %d %d\n", chosen<char>('a'), chosen<int>(1), chosen<double>(1.0));
    return 0;
}
