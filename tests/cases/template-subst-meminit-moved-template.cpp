// R5-m: a class member built from an xvalue of its own class, `: second(static_cast<T2 &&>(b))`, where that class has
// constructor templates: one that cannot deduce from it (a range's two iterators, a pointer) leaves the move or copy
// constructor, made under the class's binding; one that deduces (`U &&`) stays replayed; a class whose copy is the compiler's
// trivial one (it wrote only `B(int)`) is copied as its bytes.
#include "lifetime.h"

struct K {
    int v;
    K(int x);
    K(const K &o);
    K(K &&o);
    template <class I> K(I a, I b) : v(static_cast<int>(b - a)) { lfBuilt(this, "K"); printf("K range %d\n", v); }
    template <class U> K(U *p) : v(*p) { lfBuilt(this, "K"); printf("K pointer %d\n", v); }
    ~K();
};
K::K(int x) : v(x) { lfBuilt(this, "K"); printf("K(%d)\n", v); }
K::K(const K &o) : v(o.v + 100) { lfBuilt(this, "K"); printf("K copy %d\n", v); }
K::K(K &&o) : v(o.v + 1000) { o.v = -1; lfBuilt(this, "K"); printf("K move %d\n", v); }
K::~K() { lfGone(this, "K"); printf("~K %d\n", v); }

struct F {
    int v;
    F(int x);
    F(const F &o);
    template <class U> F(U &&u) : v(u.v + 10000) { printf("F forward %d\n", v); }
};
F::F(int x) : v(x) { printf("F(%d)\n", v); }
F::F(const F &o) : v(o.v + 100) { printf("F copy %d\n", v); }

struct B {
    int v, w;
    B(int x);
};
B::B(int x) : v(x), w(x * 2) { printf("B(%d)\n", v); }

template <class T1, class T2> struct Two {
    T1 first;
    T2 second;
    Two(const T1 &a, T2 &&b) : first(a), second(static_cast<T2 &&>(b)) {}
};

int main() {
    lfWatch();
    {
        int n[4] = {7, 8, 9, 10};
        K a(1), b(n, n + 3), c(&n[1]);
        Two<K, K> t(a, static_cast<K &&>(b));
        printf("%d %d %d %d %d\n", t.first.v, t.second.v, a.v, b.v, c.v);
        F f(3), g(4);
        Two<F, F> u(f, static_cast<F &&>(g));
        printf("%d %d\n", u.first.v, u.second.v);
        B p(5), q(6);
        Two<B, B> w(p, static_cast<B &&>(q));
        printf("%d %d %d %d\n", w.first.v, w.first.w, w.second.v, w.second.w);
    }
    return 0;
}
