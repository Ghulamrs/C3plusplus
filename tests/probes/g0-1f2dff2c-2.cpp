#include <cstdio>
struct X {
    int v;
    X(int x) : v(x) {}
    X(const X &o) = delete;
    template <class U> X(const U &o) : v(o.v + 1000) {}
};
template <class T> struct K { int go(const T &v) { T keep(v); return keep.v; } };
int main() {
    K<X> k;
    X x(1);
    printf("%d\n", k.go(x));
    return 0;
}
