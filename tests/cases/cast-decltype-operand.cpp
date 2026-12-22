// A named cast to `decltype(e)`: e is read for its type and is no operand of the cast - over a value parameter, a
// value pack's expansion, a global, an enumerator, a sum and a pointer, in a template and out of one.
extern "C" int printf(const char *, ...);

int add(int a, int b) { return a + b; }
enum { Three = 3 };
int seven = 7;

template <int N> int one() { return static_cast<decltype(N)>(N) + 1; }
template <int... Ns> int each() { return add(static_cast<decltype(Ns)>(Ns)...); }
template <int... Ns> int listed() { int a[] = { static_cast<decltype(Ns + 1)>(Ns)... }; return a[0] * 10 + a[1]; }
template <class T, int N> struct Of { static int get(T a) { return static_cast<int>(static_cast<decltype(N + a)>(a) * 2); } };

int main() {
    int a = 1, b = 2;
    const int c = 4;
    int *q = &a;
    printf("%d %d %d\n", one<5>(), each<5, 7>(), listed<3, 4>());
    printf("%d %d\n", Of<int, 4>::get(6), Of<double, 4>::get(2.5));
    printf("%d %d %d\n", static_cast<decltype(a + b)>(2.9), static_cast<decltype(seven)>(3.5), static_cast<decltype(Three + a)>(b));
    printf("%d %d\n", *const_cast<decltype(q + 0)>(&c), *reinterpret_cast<decltype(q + b)>(&b));
    return 0;
}
