#include <cstdio>
int made = 0, copied = 0, gone = 0;
struct P { int a, b; P(int x, int y) : a(x), b(y) { made++; } P(const P &o) : a(o.a), b(o.b) { copied++; } ~P() { gone++; } };
struct Q { long long v; explicit Q(long long x) : v(x) {} Q(int x, int y, int z = 4) : v(x + y + z) {} };
template <class T, class A, class B> T make2(A a, B b) { return T(a, b); }
template <class T, class A> long long one(A a) { return T(a).v; }
template <class T, class A> T conv(A a) { return T(a); }
template <class T> struct Holder {
    T t;
    template <class A, class B> Holder(A a, B b) : t(T(a, b)) {}
    template <class A> int sum(A a) const { return T(a, a).a + t.a; }
};
int main() {
    {
        P p = make2<P, int, short>(1, 2);
        Q q = make2<Q, char, long>(3, 4);
        Holder<P> h(5, 6.5);
        printf("%d %d %lld %lld %d %d\n", p.a, p.b, q.v, one<Q, int>(9), h.t.b, h.sum(7));
        printf("%d %g %lld\n", conv<int, double>(3.9), conv<double, int>(2), conv<long long, char>('a'));
    }
    printf("%d %d %d\n", made, copied > 100, gone - made - copied);
    return 0;
}
