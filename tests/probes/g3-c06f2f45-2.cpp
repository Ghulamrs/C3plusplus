#include <cstdio>
#include <new>
#include <utility>
int cp = 0, mv = 0, dflt = 0;
struct Cnt { int v; Cnt(int x = 50) : v(x) { if (x == 50) dflt++; } Cnt(const Cnt &o) : v(o.v + 1) { cp++; } Cnt(Cnt &&o) : v(o.v + 2) { mv++; } };
struct Obj { Obj(Cnt a, const Cnt &b, Cnt c) : v(a.v * 10000 + b.v * 100 + c.v) {} int v; };
struct Base { int b; Base(int x = 4, int y = 5) : b(x * 10 + y) {} virtual ~Base() {} };
struct Der : Base { int d; Der(int x, int y = 2, int z = 3) : Base(x, y), d(z) {} };
template <class T> struct Maker {
    T *last;
    Maker() : last(0) {}
    template <class A> T *one(A &&a) { return last = new T(std::forward<A>(a)); }
    template <class A, class B> T *two(A &&a, B &&b) { return last = new T(std::forward<A>(a), std::forward<B>(b)); }
    template <class A, class B, class C> T *three(A &&a, B &&b, C &&c) { return last = new T(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c)); }
    T *fixed() { return last = new T(1, 2, 3); }
    T *fixed1() { return last = new T(1); }
    template <class A> T *place(void *p, A a) { return new (p) T(a, a, a); }
};
int main() {
    Maker<Obj> m; Maker<Der> d; Cnt c(1); alignas(8) char buf[32];
    int r0 = m.three(c, 2, 3)->v, r1 = m.three(4, c, c)->v, r2 = m.three(c, c, c)->v, r3 = m.three(Cnt(2), Cnt(3), Cnt(4))->v, r4 = m.three(5, 6, 7)->v, r5 = m.fixed()->v, r6 = m.three(c, Cnt(), 9)->v, r7 = m.place(buf, 8)->v;
    Der *d1 = d.three(7, 2, 3), *d2 = d.three(7, 8, 3), *d3 = d.three(7, 8, 9), *d4 = d.fixed(), *d5 = d.three('a', 1.9, 2L);
    Base *b1 = Maker<Base>().two(4, 5), *b2 = Maker<Base>().two(6, 7);
    std::printf("%d %d %d %d %d %d %d %d\n", r0, r1, r2, r3, r4, r5, r6, r7);
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", d1->b, d1->d, d2->b, d2->d, d3->b, d3->d, d4->b, d4->d, d5->b, d5->d, b1->b, b2->b);
    std::printf("%d %d %d\n", cp, mv, dflt);
    return 0;
}
