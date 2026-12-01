// A class template's member bodies calling std::move, std::forward and function templates of their own over the class's
// members and their reference parameters: each call's arguments typed under the class's binding, then deduced (R5).
#include <stdio.h>
#include <utility>

namespace calc {
template <class T> T twice(const T &a) { return a + a; }
template <class T> void bump(T &a, const T &b) { a += b; }
}
template <class T> T thrice(const T &a) { return a + a + a; }

template <class T> struct Cell {
    T v;
    T w[2];
    Cell();
    T moved() { T r = std::move(v); return r; }
    T forwarded(T &x) { T r = std::forward<T &>(x); return r + calc::twice(v); }
    void add(const T &d) { calc::bump(v, d); calc::bump(w[1], d); }
    T sum() { return thrice(w[0]) + std::move(w[1]); }
    T both(T &x, const T &y) { calc::bump(x, y); return calc::twice(x) + thrice(y); }
};
template <class T> Cell<T>::Cell() : v(1) { w[0] = 2; w[1] = 3; }

int main() {
    Cell<int> ci;
    printf("%d\n", ci.moved());
    int k = 5;
    printf("%d\n", ci.forwarded(k));
    ci.add(4);
    printf("%d %d %d\n", ci.v, ci.w[1], ci.sum());
    const int b = ci.both(k, 2);
    printf("%d %d\n", b, k);
    Cell<double> cd;
    double x = 1.5;
    cd.add(0.25);
    printf("%.2f %.2f %.2f\n", cd.moved(), cd.forwarded(x), cd.sum());
    const double y = cd.both(x, 0.5);
    printf("%.2f %.2f\n", y, x);
    Cell<long long> cl;
    long long n = 7;
    printf("%lld %lld\n", cl.both(n, 3), cl.sum());
    return 0;
}
