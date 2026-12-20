#include <cstdio>
int dtors = 0;
template <class T> struct Plain { T a; T b[2]; };
template <class T> struct Dtor { T a; ~Dtor() { dtors++; } };
template <class T> struct Virt { T a; virtual int f() const { return 5; } };
template <class T> struct Copy { T a; Copy() = default; Copy(const Copy &o) : a(o.a) {} };
template <class T> struct Member { Plain<T> p; Dtor<T> d; };
union U { int i; float f; };
template <class T> T first(const Plain<T> &p) { return p.a + p.b[0] + p.b[1]; }
template <class T> T val(Plain<T> p) { p.a = 4; return p.a + p.b[1]; }
template <class T> int vf(const Virt<T> &v) { return v.f() + (int)v.a; }
template <class T> int cp(Copy<T> c) { return (int)c.a; }
template <class T> struct Host {
    T seed;
    T zero() const { return first(Plain<T>()) + val(Plain<T>()); }
    Plain<T> give() const { return Plain<T>(); }
    Plain<T> local() const { Plain<T> p = Plain<T>(); p.a = seed; return p; }
    int dt() const { return (int)Dtor<T>().a + (int)Member<T>().p.a; }
    int virt() const { return vf(Virt<T>()); }
    int copy() const { return cp(Copy<T>()); }
    int uni() const { return U().i; }
    template <class V> int other(V v) const { return (int)first(Plain<V>()) + (int)Plain<T>().a + (int)v; }
};
int main() {
    Host<int> h = {3}; Host<double> d = {2.5}; Host<char> c = {'c'};
    printf("%d %g %d %d %g %d\n", h.zero(), d.zero(), c.zero(), h.give().b[1] + h.local().a, d.local().a + d.give().a, c.local().a);
    int a1 = h.dt(), a2 = d.dt(), a3 = h.virt(), a4 = d.virt(), a5 = h.copy(), a6 = c.copy(), a7 = h.uni();
    printf("%d %d %d %d %d %d %d %d\n", a1, a2, a3, a4, a5, a6, a7, dtors);
    printf("%d %d\n", h.other(2.5), d.other('a'));
    return 0;
}
