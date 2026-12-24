// [basic.start.term]/1 through a template: a static data member laid down as data, and a static local of a type parameter.
#include "lifetime.h"
struct Watch { Watch() { atexit(lfReport); } } watch;
struct A { int k; ~A() { printf("~A %d\n", k); lfGone(this, "A"); } };
void mark(const A &a) { lfBuilt(&a, "A"); }

template <class T> struct G { static T t; static int read() { return t.k; } };
template <class T> T G<T>::t = { 16 };
template <class T> struct L {
    static int keep(int n) {
        static T l = { 30 };
        static T m;
        static T two[2] = { { 32 }, { 33 } };
        if (m.k == 0) { mark(l); mark(m); mark(two[0]); mark(two[1]); }
        m.k = 31;
        return l.k + m.k + two[1].k + n;
    }
};
template <class T> int held(int n) {
    static T l = { 40 };
    static const T c = { 41 };
    if (n == 1) { mark(l); mark(c); }
    return l.k + c.k + n;
}

int main() {
    mark(G<A>::t);
    printf("%d\n", G<A>::read());
    int a = held<A>(1), b = held<A>(2);
    printf("%d %d\n", a, b);
    int c = L<A>::keep(1), d = L<A>::keep(2);
    printf("%d %d\n", c, d);
    return 0;
}
