// cx-m87am: a named, scoped or based local enumeration over the parameters: each enumerator has its value under the binding,
// one after another and through its enumeration, and a value a binding gives fits the enum-base ([dcl.enum]/5).
extern "C" int printf(const char *, ...);
template <class T> int named(T) { enum K { A = sizeof(T), B = A * 2, C }; K v = B; return A * 100 + v * 10 + C; }
template <class T> int held(T) { enum K { A = sizeof(T), B = A * 2, C }; int v = B; return A * 100 + v * 10 + C; }
template <class T> int scoped(T) { enum class S : short { L = sizeof(T) * 100, M }; return static_cast<int>(S::L) + static_cast<int>(S::M); }
template <class T> int based(T) { enum : unsigned char { E = sizeof(T) * 30, F }; enum U : signed char { G = E / 30 - 9 }; return E + F * 1000 + U::G; }
template <class T> int local(T) { const int k = sizeof(T); enum { E = k + 1, F = k > 3 ? E : 50 }; enum class S { L = k * 2 }; return E * 100 + F + static_cast<int>(S::L) * 10000; }
template <class T> int chosen(T, int i) { enum K { A = sizeof(T), B = A + 8 }; switch (i) { case A: return 1; case K::B: return 2; } return 3; }
template <class T> struct M { int h() { enum K { A = sizeof(T), B }; return A * 10 + B; } };
#define THREE(f) printf(#f " %d %d %d\n", f('a'), f(1), f(1.5))
int main() {
    THREE(named); THREE(held); THREE(scoped); THREE(based); THREE(local);
    printf("%d %d %d %d\n", chosen('a', 1), chosen('a', 9), chosen(1, 1), chosen(1, 12));
    M<char> x; M<double> y;
    printf("%d %d\n", x.h(), y.h());
    return 0;
}
