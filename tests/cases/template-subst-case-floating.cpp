// cx-m87ap: a `case`, a static_assert and a local enumerator over a cast of a floating value of the parameter's type ([expr.const]).
extern "C" int printf(const char *, ...);
template <class T> int label(int n) { switch (n) { case static_cast<int>(T(3.75)): return 1; case static_cast<int>(T(2.5) * T(4)): return 2; } return 0; }
template <class T> int truth(int n) { switch (n) { case static_cast<bool>(T(0.5)): return 1; default: return 0; } }
template <class T, int N> int within(int n) { switch (n) { case static_cast<int>(T(N) + T(0.5)): return 1; default: return 0; } }
template <class T> int asserted(T) { static_assert(static_cast<int>(T(1.5)) == 1, "one"); return 1; }
int main() {
    printf("%d %d %d %d\n", label<int>(3), label<int>(8), label<double>(10), label<float>(8));
    printf("%d %d %d\n", truth<int>(0), truth<double>(1), truth<float>(0));
    printf("%d %d %d\n", within<double, 4>(4), within<int, 9>(9), within<float, -3>(-2));
    printf("%d %d\n", asserted(1), asserted(1.0));
    return 0;
}
