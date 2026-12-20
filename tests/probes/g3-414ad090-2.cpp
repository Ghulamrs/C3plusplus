#include <cstdio>
#include <new>
#include <utility>
int built = 0, gone = 0;
struct Base { int a; Base(int x) : a(x) { built++; } virtual ~Base() { gone++; } virtual int id() const { return a; } };
struct Der : Base { long b; double c; Der(int x, long y, double z) : Base(x), b(y), c(z) {} int id() const { return a + (int)b + (int)c; } };
struct Thrower { int v; Thrower(int a, int b) : v(a + b) { if (b < 0) throw a; } };
template <class T> struct Pool {
    alignas(16) char buf[4][48]; int n;
    Pool() : n(0) {}
    template <class... A> T *emplace(A &&... a) { T *p = new (buf[n]) T(std::forward<A>(a)...); n++; return p; }
    template <class A, class B, class C> Der *as(A &&a, B &&b, C &&c) { return new (buf[n++]) Der(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c)); }
    template <class... A> T &ref(A &&... a) { return *new (static_cast<void *>(buf[n++])) T(std::forward<A>(a)...); }
    template <class A, class B> T *two(A &&a, B &&b) { return new (buf[n++]) T(std::forward<A>(a), std::forward<B>(b)); }
};
struct Pt { int x, y; Pt(int a, int b) : x(a), y(b) {} };
int main() {
    Pool<Der> p; Pool<Base> pb; Pool<Pt> pp; Pool<Thrower> pt;
    Der *d = p.emplace(1, 2L, 3.5); Base *b = pb.as(4, 5L, 6.0); Base *b1 = pb.emplace(9);
    int lx = 7; const int cy = 8;
    Pt *q = pp.emplace(lx, cy), &qr = pp.ref(cy, lx), *q2 = pp.two(lx, 5), *q3 = pp.two(3, cy);
    int caught = 0;
    try { pt.emplace(1, 2); pt.emplace(5, -1); } catch (int e) { caught = e; }
    int ids = d->id() * 10000 + b->id() * 100 + b1->id();
    d->~Der(); b->~Base(); b1->~Base();
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", ids, q->x, q->y, qr.x, qr.y, q2->y, q3->x, caught, pt.n, pp.n, built, gone);
    return 0;
}
