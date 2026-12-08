// R5 (m8r5e45): a function template written `static` (Overload.cpp's argumentTypes, ParserInit.cpp's roundTrips<F>) is
// internal wherever it is made, as its replay is; one in an unnamed namespace is still refused by name.
#include <stdio.h>

template <class F> static bool fits(long long v) { return static_cast<long long>(static_cast<F>(v)) == v; }
template <class C> static int total(const C *p, int n) {
    int s = 0;
    for (int i = 0; i < n; i++) s += p[i];
    return s;
}
namespace {
template <class T> T twice(T x) { return x + x; }
}

int main() {
    const short a[3] = { 2, 5, 9 };
    const int b[2] = { 40, 2 };
    printf("%d %d %d %d\n", fits<signed char>(100), fits<signed char>(300), fits<short>(-5), total(a, 3));
    printf("%d %d %d\n", total(b, 2), twice(21), static_cast<int>(twice(1.5) * 2));
    return 0;
}
