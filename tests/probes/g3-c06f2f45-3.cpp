#include <cstdio>
#include <memory>
#include <utility>
struct Over {
    Over(int a, long b = 7) : w(1), v(a + b) {}
    Over(double a) : w(3), v((long)a) {}
    Over(const char *s, int n = 2, int m = 3) : w(4), v(s[0] + n + m) {}
    Over(long a, long b, long c = 100) : w(5), v(a + b + c) {}
    Over(double a, double b) : w(6), v((long)(a + b)) {}
    int w; long v;
};
template <class T, class... A> T *heap(A &&... a) { return new T(std::forward<A>(a)...); }
template <class T, class A> T local(A a) { T t(a); return t; }
template <class T, class A> int direct(A a) { return T(a).w; }
template <class T, class A> int brace(A a) { T t{a}; return t.w; }
template <class T, class A, class B> int two(A a, B b) { T t(a, b); return t.w * 1000 + (int)t.v; }
template <class T> struct Holder {
    T m;
    template <class A> Holder(A a) : m(a) {}
    template <class A, class B> Holder(A a, B b) : m(a, b) {}
};
template <class T, class... A> std::unique_ptr<T> owned(A &&... a) { return std::unique_ptr<T>(new T(std::forward<A>(a)...)); }
int main() {
    Over *h1 = heap<Over>(1), *h2 = heap<Over>(2.5), *h3 = heap<Over>("a"), *h4 = heap<Over>(1L, 2L), *h5 = heap<Over>(1.5, 2.5), *h6 = heap<Over>("a", 5), *h7 = heap<Over>((short)1), *h8 = heap<Over>(1, 2);
    Over l1 = local<Over>(1), l2 = local<Over>('c'), l3 = local<Over>(2.5f);
    int d1 = direct<Over>(1), d2 = direct<Over>(1u), b1 = brace<Over>(1), t1 = two<Over>(1, 2L), t2 = two<Over>(1L, 2L), t3 = two<Over>(1.0, 2.0);
    Holder<Over> m1(1), m2(2.5), m3(1L, 2L), m4(1, 5L);
    std::unique_ptr<Over> o1 = owned<Over>(1), o2 = owned<Over>(1L, 2L);
    std::printf("%d%ld %d%ld %d%ld %d%ld %d%ld %d%ld %d%ld %d%ld | %d %d %d | %d %d %d %d %d %d | %d %d %d %d | %d %d\n", h1->w, h1->v, h2->w, h2->v, h3->w, h3->v, h4->w, h4->v, h5->w, h5->v, h6->w, h6->v, h7->w, h7->v, h8->w, h8->v,
        l1.w, l2.w, l3.w, d1, d2, b1, t1, t2, t3, m1.m.w, m2.m.w, m3.m.w, m4.m.w, o1->w, o2->w);
    return 0;
}
