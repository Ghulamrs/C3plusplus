// cx-m87am: a local enumerator, a const local defined from it and a written value over sizeof(T), each held in a type of the
// body: a template argument, a bound, a call's list. Its value there is the binding's.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; };
template <int N> int val() { return N * 3; }
template <class T> int argument(T) { enum { E = sizeof(T), F = E * 2, G }; return Tag<E>::v + Tag<F + 1>::v * 100 + Tag<G>::v * 10000; }
template <class T> int bound(T) { enum { E = sizeof(T) }; int x[E + 1] = { 3 }; return static_cast<int>(sizeof x / sizeof x[0]) + x[0] + x[E]; }
template <class T> int constant(T) { enum { E = sizeof(T) }; const int k = E; return Tag<k>::v + k; }
template <class T> int written(T) { return val<sizeof(T)>() + val<static_cast<int>(sizeof(T)) + 1>() * 100; }
#define THREE(f) printf(#f " %d %d %d\n", f('a'), f(1), f(1.5))
int main() {
    THREE(argument); THREE(bound); THREE(constant); THREE(written);
    return 0;
}
