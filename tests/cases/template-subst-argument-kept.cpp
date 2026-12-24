// cx-m87af: a class template's value argument over a dependent sizeof, or a const local made from one, is kept as its expression
// and folded under each binding by the made body; one the binding does not fold (below zero) stays the replay's.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; static int g() { return N; } };
template <class T> int direct(T) { return Tag<sizeof(T)>::v; }
template <class T> int local(T) { const int k = sizeof(T); return Tag<k>::v + k; }
template <class T> int chained(T) { const int k = sizeof(T); const int m = k * 2 + 1; return Tag<m>::g() * 100 + Tag<m - k>::v; }
template <class T> int typed(T) { const int k = sizeof(T); Tag<k + 1> t; (void)t; return static_cast<int>(sizeof(Tag<k>)) * 100 + Tag<k + 1>::g(); }
template <class T> int pointer(T) { const int k = sizeof(T *) / sizeof(T *); return Tag<k>::v; }
template <class T, int N> int mixed(T) { const int k = sizeof(T) + N; return Tag<k>::v * 100 + Tag<N>::g(); }
template <class T> int shadowed(T) { const int k = sizeof(T); int t = Tag<k>::v; { const int k = 3; t += Tag<k>::v * 100; } return t; }
template <class T> int below(T) { const int k = sizeof(T); return Tag<k - 100>::g(); }
template <class T> int chosen(T) { const int k = sizeof(T); return Tag<(k > 2 ? k : 7)>::v; }
template <class T> struct B {
    template <class U> int g(U) const { const int k = sizeof(T) * 10 + sizeof(U); return Tag<k>::v; }
    int h() const { const int k = sizeof(T); return Tag<k + 2>::g(); }
};
int main() {
    printf("%d %d %d\n", direct('a'), direct(1), direct(1.5));
    printf("%d %d %d\n", local('a'), local(1), local(1.5));
    printf("%d %d %d\n", chained('a'), chained(1), chained(1.5));
    printf("%d %d %d\n", typed('a'), typed(1), typed(1.5));
    printf("%d %d\n", pointer('a'), pointer(1.5));
    printf("%d %d %d\n", mixed<char, 3>('a'), mixed<int, 3>(1), mixed<double, 5>(1.5));
    printf("%d %d %d\n", shadowed('a'), shadowed(1), shadowed(1.5));
    printf("%d %d %d\n", below('a'), below(1), below(1.5));
    printf("%d %d %d\n", chosen('a'), chosen(1), chosen(1.5));
    B<char> b; B<int> c;
    printf("%d %d %d %d\n", b.g(1), c.g('a'), b.h(), c.h());
    return 0;
}
