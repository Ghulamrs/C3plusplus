#include <cstdio>
#include <new>
int made = 0, gone = 0, allocs = 0;
struct Plain { long n; };
struct Ctor { long n; Ctor() : n(7) { made++; } };
struct Dtor { long n; ~Dtor() { gone++; } };
struct Virt { long n; virtual long get() { return n; } };
struct Init { long n = 42; };
struct Alloc { long n; static void *operator new(std::size_t s) { allocs++; return ::operator new(s); } static void operator delete(void *p) { ::operator delete(p); } };
struct Mem { Ctor c; };
struct Derived : Ctor {};
template <class T> struct Ptr {
    T *obj; long *cnt;
    template <class U> Ptr(U *p) : obj(p), cnt(p ? new long : 0) { if (cnt) *cnt = 1; }
    ~Ptr() { delete cnt; }
};
template <class C> struct Own {
    C *c; int tag;
    template <class U> explicit Own(U *p) : c(p ? new C : 0), tag(p ? 1 : 0) { if (c && !tag) c->n = 0; }
    template <class U> Own(U *p, int) : c(p ? new C() : 0), tag(2) {}
    template <class U> Own(U *p, char) : c(!p ? 0 : new C), tag(3) {}
    long n() const { return c ? c->n : -1; }
    ~Own() { delete c; }
};
int main() {
    int x = 0; int *nul = 0;
    Ptr<int> p(&x), q(nul);
    Own<Plain> a(&x, 0), a0(nul), a1(&x); a1.c->n = 5;
    Own<Ctor> b(&x), b2(&x, 'c'), b0(nul);
    Own<Dtor> d(&x, 0); Own<Virt> v(&x, 0); v.c->n = 9; Own<Init> i(&x), i2(&x, 0); Own<Alloc> al(&x, 0); Own<Mem> m(&x); Own<Derived> de(&x, 'c');
    std::printf("%ld %d %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld\n", *p.cnt, q.cnt == 0, a.n(), a0.n(), a1.n(), b.n(), b2.n(), b0.n(), d.n(), v.c->get(), i.n(), i2.n(), al.n(), m.c->c.n, de.n());
    std::printf("%d %d %d\n", made, gone, allocs);
    return 0;
}
