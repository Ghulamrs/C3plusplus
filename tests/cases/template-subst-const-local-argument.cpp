// cx-mend10: a const local made from sizeof(T), sizeof... or a cast to T is value-dependent ([temp.dep.constexpr]/2): as a template
// argument, a bound and a local's own initialiser it has each binding's value, not the read's stand-in.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; static int g() { return N; } };
template <class T> struct Meas { static const int s = sizeof(T); };
template <class T> int plain(T) { const int k = sizeof(T); return Tag<k>::v + k; }
template <class T> int chain(T) { const int k = sizeof(T); const int m = k + 1; return Tag<m>::v * 10 + Tag<m>::g(); }
template <class T> int through(T) { const int k = Meas<T>::s; return Tag<k>::v; }
template <class T> int converted(T) { const int k = static_cast<T>(300) == 300; return Tag<k + 1>::v; }
template <class T> int bound(T) { const int k = sizeof(T); T a[k][k + 1]; a[0][0] = T(2); return static_cast<int>(sizeof a / sizeof a[0][0]) + static_cast<int>(a[0][0]); }
template <class T> int shadow(T) { const int k = sizeof(T); int t = Tag<k>::v; { const int k = 3; t += Tag<k>::v * 100; } return t; }
template <class T> int lambda(T) { const int k = sizeof(T); return [](int x) { return x + Tag<k>::v; }(1); }
template <class... T> int pack(T...) { const int k = sizeof...(T); int a[k + 1] = { 2 }; return Tag<k>::v * 100 + static_cast<int>(sizeof a / sizeof(int)) * 10 + a[0]; }
template <class T> struct B {
    template <class U> int g(U) const { const int k = sizeof(T) * 10 + sizeof(U); return Tag<k>::v; }
};
int main() {
    printf("%d %d %d\n", plain('a'), plain(1), plain(1.5));
    printf("%d %d %d\n", chain('a'), chain(1), chain(1.5));
    printf("%d %d %d\n", through('a'), through(1), through(1.5));
    printf("%d %d\n", converted(1), converted(static_cast<unsigned char>(1)));
    printf("%d %d %d\n", bound('a'), bound(1), bound(1.5));
    printf("%d %d %d\n", shadow('a'), shadow(1), shadow(1.5));
    printf("%d %d %d\n", lambda('a'), lambda(1), lambda(1.5));
    printf("%d %d %d\n", pack(1), pack(1, 'a', 2.5), pack());
    B<char> b; B<int> c;
    printf("%d %d\n", b.g(1), c.g('a'));
    return 0;
}
