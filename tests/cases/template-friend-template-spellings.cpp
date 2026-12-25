// Friend templates whose definitions spell the same parameters another way: east const, a typedef, renamed and unnamed
// parameters, a default, U (&)[N]. Each is the friend, [temp.over.link]/5-6; clang's output.
#include <cstdio>
namespace m { template <class A, class B> struct Pr { A a; B b; }; }
typedef unsigned int uint;
template <class T> class Q {
    T v; int w;
public:
    Q(T x) : v(x), w(3) {}
    template <class U> friend int east(const Q<U> &q);
    template <class U> friend int unnamedP(Q<U> &, U);
    template <typename A, class B> friend int two(Q<A> &a, const Q<B> &b);
    template <class U> friend int withDefault(Q<U> &q, int k);
    template <class U> friend int typed(Q<U> &q, uint k);
    template <class U> friend int ptr(Q<U> const *p, U const &x);
    template <class U> friend int nestedT(m::Pr<Q<U>, int> &p);
    template <class U, int N> friend int arr(Q<U> &q, U (&a)[N]);
    template <class U> friend int over(Q<U> &q);
    template <class U> friend int over(Q<U> &q, int);
    template <class U> friend U *ret(Q<U> &q);
    template <int N> friend int nt(Q<int> &q);
};
template <class X> int east(Q<X> const &q) { return q.w; }
template <class X> int unnamedP(Q<X> &q, X x) { return q.w + (int)x; }
template <class T1, class T2> int two(Q<T1> &p, Q<T2> const &r) { return p.w * 10 + r.w; }
template <class X> int withDefault(Q<X> &q, int k = 4) { return q.w + k; }
template <class X> int typed(Q<X> &q, unsigned k) { return q.w + k; }
template <class X> int ptr(const Q<X> *p, const X &x) { return p->w + (int)x; }
template <class X> int nestedT(m::Pr<Q<X>, int> &p) { return p.a.w + p.b; }
template <class X, int M> int arr(Q<X> &q, X (&a)[M]) { return q.w + M; }
template <class X> int over(Q<X> &q) { return q.w; }
template <class X> int over(Q<X> &q, int k) { return q.w * k; }
template <class X> X *ret(Q<X> &q) { return &q.v; }
template <int K> int nt(Q<int> &q) { return q.w + K; }
int main() {
    Q<int> q(5); Q<char> c('a'); m::Pr<Q<int>, int> p = { q, 9 }; int a[4] = {0};
    std::printf("%d %d %d %d %d\n", east(q), unnamedP(q, 2), two(q, c), withDefault(q), typed(q, 6u));
    std::printf("%d %d %d %d %d\n", ptr(&q, 8), nestedT(p), arr(q, a), over(q), over(q, 7));
    std::printf("%d %d\n", *ret(q), nt<2>(q)); return 0;
}
