#include <cstdio>
#include <functional>
int copies = 0;
struct M { int v; M(int x) : v(x) {} M(const M &o) : v(o.v) { copies++; } };
struct A { int v; int w; A &operator=(const A &o) { v = o.v + 1; w = o.w; return *this; } };
struct V { int v; virtual int get() const { return v; } };
int mo(M m) { return m.v; }
int ao(A a) { return a.v + a.w; }
int vo(V v) { return v.get(); }
int two(M a, int k, M b) { return a.v * k + b.v; }
template <class T> struct Box {
    int (*f)(T);
    int run(T t) const { return f(t); }
    int local(T t) const { int (*g)(T) = f; return g(t); }
    int ref(const T &t) const { return f(t); }
};
template <class T> int viaMember(const Box<T> &b, T t) { return b.f(t); }
template <class T> int viaParam(int (*f)(T), const T &t) { return f(t); }
template <class T> int viaTwo(int (*f)(T, int, T), const T &a, const T &b) { return f(a, 3, b); }
int main() {
    M m(7); A a = {1, 2}; V v; v.v = 9;
    Box<M> bm = {mo}; Box<A> ba = {ao}; Box<V> bv = {vo};
    int r1 = bm.run(m), r2 = bm.local(m), r3 = bm.ref(m), r4 = viaMember(bm, m), r5 = viaParam(mo, m), r6 = viaTwo(two, m, m);
    int c1 = copies;
    int s1 = ba.run(a), s2 = ba.local(a), s3 = ba.ref(a), s4 = viaMember(ba, a), s5 = viaParam(ao, a);
    int t1 = bv.run(v), t2 = bv.local(v), t3 = bv.ref(v), t4 = viaMember(bv, v), t5 = viaParam(vo, v);
    std::function<int(M)> fm = mo; std::function<int(A)> fa = ao; std::function<int(V)> fv = vo;
    printf("%d %d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6, c1 > 0);
    printf("%d %d %d %d %d %d %d %d %d %d\n", s1, s2, s3, s4, s5, t1, t2, t3, t4, t5);
    printf("%d %d %d\n", fm(m), fa(a), fv(v));
    return 0;
}
