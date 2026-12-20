#include <cstdio>
struct Cnt { int v; Cnt(int x = 50) : v(x) {} Cnt(const Cnt &o) : v(o.v + 1) {} };
struct Obj { Obj(Cnt a, const Cnt &b = Cnt()) : v(a.v * 100 + b.v) {} int v; };
template <class T> struct Maker {
    template <class A> T *one(A &a) { return new T(a); }
};
int main() {
    Maker<Obj> m; Cnt c(1);
    Obj *o = m.one(c);
    std::printf("%d\n", o->v);
    delete o;
    return 0;
}
