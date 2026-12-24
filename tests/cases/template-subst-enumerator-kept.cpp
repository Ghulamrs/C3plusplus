// cx-m87af: a local enumerator over a dependent sizeof has its value under each binding wherever its name is read; where the
// read holds it in a type, a static or a named enumeration, the body is the replay's.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; };
template <class T> int plain(T) { enum { E = sizeof(T), F = E + 1, G }; return E * 100 + F * 10 + G; }
template <class T> int looped(T) { enum { E = sizeof(T) }; int t = 0; for (int i = 0; i < E; i++) t += E; return t; }
template <class T> int label(T) { enum { E = sizeof(T) }; int t = 0; for (int i = 0; i < 10; i++) switch (i) { case E: t += 10; break; case E + 1: t += 100; break; default: t++; } return t; }
template <class T> int argument(T) { enum { E = sizeof(T) }; return Tag<E>::v + Tag<E + 1>::v * 100; }
template <class T> int bound(T) { enum { E = sizeof(T) }; int x[E + 1] = { 3 }; return static_cast<int>(sizeof x / sizeof x[0]) + x[0] + static_cast<int>(sizeof(char[E + 2])) * 100; }
template <class T> int constant(T) { enum { E = sizeof(T) }; const int k = E; return Tag<k>::v + k; }
template <class T> int still(T) { enum { E = sizeof(T) }; static int s = E + 1; static const int c = E; return s * 100 + c; }
template <class T> int second(T) { enum { E = sizeof(T) }; enum K { A = E + 1, B }; enum { C = E * 2 }; return A * 100 + B * 10 + C; }
template <class T> int braced(T) { enum { E = sizeof(T) }; char c{E}; int a[] = { E, E + 1 }; return c + a[1] * 10; }
template <class T> int pointed(T) { enum { E = sizeof(T *) / sizeof(T *) - 1 + sizeof(T) }; return E; }
template <class T> int wide(T) { enum { E = sizeof(T) * 1000000 }; return E / 1000; }
template <class T> int chosen(T) { enum { E = sizeof(T) > 2 ? 40 : 30, F = sizeof(T) == 1 }; return E + F; }
template <class T> int asserted(T) { enum { E = sizeof(T) }; static_assert(E > 0, "sized"); return E; }
template <class T> int inner(T) { enum { E = sizeof(T) }; return [](int x) { return x + E; }(1); }
template <class T> struct M {
    int h() { enum { E = sizeof(T) }; return E + 1; }
    template <class U> int i(U) { enum { E = sizeof(U) + sizeof(T) }; return E; }
};
#define THREE(f) printf(#f " %d %d %d\n", f('a'), f(1), f(1.5))
#define ONE(f) printf(#f " %d\n", f(1))
int main() {
    THREE(plain); THREE(looped); THREE(label); THREE(braced); THREE(pointed); THREE(wide);
    ONE(argument); ONE(bound); ONE(constant); ONE(still); ONE(second); ONE(chosen); ONE(asserted); ONE(inner);
    M<char> x; M<int> y;
    printf("%d %d %d %d\n", x.h(), y.h(), x.i(1.5), y.i('a'));
    return 0;
}
