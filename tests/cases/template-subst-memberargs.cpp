// [temp.res]/8: a template's constructor that gives a member of a dependent class several arguments is read once
// as written; the constructor those arguments call is the instance's to choose ([class.base.init]/7).
#include <cstdio>
struct P { int a, b; P(int x, int y) : a(x), b(y) {} };
struct Three { int a, b, c; Three(int x, int y, int z) : a(x), b(y), c(z) {} };
template <class V> struct Two {
    V v;
    Two(int a, int b) : v(a, b) {}
};
template <class V> struct Many {
    V v;
    template <class A> Many(A a, A b, A c) : v(a, b, c) {}
};
int main() {
    Two<P> t(3, 4);
    Many<Three> m(5, 6, 7);
    std::printf("%d %d %d %d %d\n", t.v.a, t.v.b, m.v.a, m.v.b, m.v.c);
    return 0;
}
