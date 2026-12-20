#include <cstdio>
#include <new>
int copies = 0, others = 0;
struct X {
    int v;
    X(int x) : v(x) {}
    X(const X &o, int extra = 7) : v(o.v + extra) { copies++; }
    X(X &o) : v(o.v + 50) { others++; }
    template <class U> X(const U &o, char = 'a') : v(-1) { others += 10; }
};
struct Z {
    int v;
    Z(int x) : v(x) {}
    Z(const Z &o, long = 0) : v(o.v + 3) { copies++; }
    template <class U> Z(const U &o) : v(-1) { others += 100; }
};
template <class T> struct K {
    char buf[sizeof(T)];
    int go(const T &v) { T keep(v); T *p = new (buf) T(v); int r = keep.v * 1000 + p->v; p->~T(); return r; }
    int gom(T &v) { T keep(v); const T &c = keep; T again(c); return keep.v * 1000 + again.v; }
};
int main() {
    K<X> k; X x(1);
    K<Z> kz; Z z(2);
    printf("%d %d %d %d\n", k.go(x), k.gom(x), kz.go(z), kz.gom(z));
    printf("%d %d\n", copies, others);
    return 0;
}
