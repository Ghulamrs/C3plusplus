#include <cstdio>
struct D1 { int v; };
struct D2 { int v; };
struct C {
    int v;
    C(int x) : v(x) {}
    C(const D1 &d) : v(d.v + 10) {}
    C(D2 d) : v(d.v + 20) {}
};
template <class T> struct Src {
    T base;
    D1 d1() const { D1 d = {(int)base}; return d; }
    D2 d2() const { D2 d = {(int)base}; return d; }
};
template <class T> struct Use {
    typedef C target;
    Src<T> s;
    target ret1() { return s.d1(); }
    target ret2() { return s.d2(); }
    target ret3(int k) { if (k == 1) return s.d1(); return s.d2(); }
    C ret4() { return s.d1(); }
};
int main() {
    Use<int> u = {{1}}; Use<double> w = {{2.5}};
    printf("%d %d %d %d %d %d\n", u.ret1().v, w.ret1().v, u.ret2().v, w.ret3(1).v, u.ret3(2).v, w.ret4().v);
    return 0;
}
