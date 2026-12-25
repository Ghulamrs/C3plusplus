#include <cstdio>
typedef int (*Fn)(int); typedef unsigned long ulong_t; struct W { typedef int I; enum { n = 2 }; };
template <class T> class Q {
    int w;
public:
    Q() : w(3) {}
    template <class U> friend int byTypedef(Q<U> &q, Fn f);
    template <class U> friend int longs(Q<U> &q, unsigned long int a, long b, short c);
    template <class U> friend int member(Q<U> &q, W::I k);
    template <class U> friend int decays(Q<U> &q, int a[], const int k);
    template <class U> friend int deep(Q<U> &q, U const *const *p, U *const r);
    template <class U> friend int self(const Q &q, U k);
};
template <class X> int byTypedef(Q<X> &q, int (*f)(int)) { return f(q.w); }
template <class X> int longs(Q<X> &q, ulong_t a, long int b, short int c) { return q.w + (int)a + (int)b + c; }
template <class X> int member(Q<X> &q, int k) { return q.w + k; }
template <class X> int decays(Q<X> &q, int *a, int k) { return q.w + a[0] + k; }
template <class X> int deep(Q<X> &q, const X *const *p, X *r) { return q.w + (int)**p + (int)*r; }
template <class X> int self(const Q<int> &q, X k) { return q.w + (int)k; }
int inc(int k) { return k + 1; }
int main() {
    Q<int> q; int a[2] = {4, 5}; const int *p = a;
    std::printf("%d %d %d %d %d %d\n", byTypedef(q, inc), longs(q, 1ul, 2l, 3), member(q, 6), decays(q, a, 1), deep(q, &p, a), self(q, 'a')); return 0;
}
