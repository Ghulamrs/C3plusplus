#include <cstdio>
#include <utility>
int cp = 0, tp = 0, etp = 0, gone = 0;
template <class T> struct Sp {
    T *p;
    Sp() : p(0) {}
    template <class U> explicit Sp(U *q) : p(q) { etp++; }
    Sp(const Sp &o) : p(o.p) { cp++; }
    template <class U> Sp(const Sp<U> &o) : p(o.p) { tp++; }
    T *operator->() const { return p; }
};
template <class T> struct Imp {
    T *p;
    template <class U> Imp(U *q) : p(q) { tp++; }
    Imp(const Imp &o) : p(o.p) { cp++; }
};
template <class T> Sp<T> make() { return Sp<T>(new T()); }
template <class T, class A> Sp<T> make(A &&a) { return Sp<T>(new T(std::forward<A>(a))); }
template <class T, class A, class B> Sp<T> make(A &&a, B &&b) { return Sp<T>(new T(std::forward<A>(a), std::forward<B>(b))); }
template <class T, class A> Imp<T> imake(A &&a) { return Imp<T>(new T(std::forward<A>(a))); }
template <class T> int use(Sp<T> s) { return s->v; }
template <class T> int byMake(int k) { return use<T>(make<T>(k)) + use(make<T>(k, k)); }
struct Base { int v; Base() : v(1) {} Base(int x) : v(x) {} Base(int x, int y) : v(x + y) {} };
struct Der : Base { Der(int x) : Base(x * 3) {} };
int main() {
    Sp<Base> a = make<Base>(), b = make<Base>(5), c = make<Base>(2, 3);
    Sp<Base> d = make<Der>(4);
    Sp<Base> e(make<Der>(6));
    int lv = 8; const int clv = 9;
    Sp<Base> f = make<Base>(lv), g = make<Base>(clv), h = make<Base>(lv, clv);
    Imp<Base> i = imake<Base>(7), j = imake<Base>(lv);
    int m = byMake<Base>(10);
    std::printf("%d %d %d %d %d %d %d %d %d %d %d\n", a->v, b->v, c->v, d->v, e->v, f->v, g->v, h->v, i.p->v, j.p->v, m);
    std::printf("%d %d\n", etp, tp >= 4);
    return 0;
}
