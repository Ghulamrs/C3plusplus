// R5-b: `T()` of a scalar or a pointer in a body made under the binding - value-initialised, its zero.
#include <cstdio>

template <class T> T zero() { return T(); }
template <class T> T sumFrom(const T *a, int n) { T s = T(); for (int i = 0; i < n; i++) s = s + a[i]; return s; }
template <class T> bool isZero(T v) { return v == T(); }
template <class T> T *none(T &) { typedef T *P; return P(); }

int main() {
    const int a[3] = { 4, 5, 6 };
    const double d[2] = { 1.25, 2.5 };
    int x = 9;
    std::printf("%d %g %d %d\n", zero<int>(), zero<double>(), zero<char>() == 0, zero<bool>() ? 1 : 0);
    std::printf("%d %g\n", sumFrom(a, 3), sumFrom(d, 2));
    std::printf("%d %d %d\n", isZero(0), isZero(3u), isZero(0.0));
    std::printf("%d %d\n", none(x) == 0, zero<int *>() == 0);
    return 0;
}
