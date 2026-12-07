// R5-e: a local of a class the read named over its parameters (`T x(a)`, `Hold<T> h(5)`), built by the constructor the
// binding chooses and destroyed at its scope's end, in members of `Box<T>` under T = a class with a destructor (ledger 0).
#include "lifetime.h"

struct K { int v; K(); K(int a); K(const K &o); ~K(); };
K::K() : v(1) { lfBuilt(this, "K"); }
K::K(int a) : v(a) { lfBuilt(this, "K"); }
K::K(const K &o) : v(o.v + 10) { lfBuilt(this, "K"); }
K::~K() { lfGone(this, "K"); }

struct P { int v; P(int a); };
P::P(int a) : v(a * 2) {}

template <class T> struct Hold { T t; int n; Hold(int k); };
template <class T> Hold<T>::Hold(int k) : t(k), n(k) {}

template <class T> struct Box {
    T *p_;
    int one() { T x; return x.v + p_->v; }
    int two(int a) { T x(a); T y(x); return x.v + y.v; }
    int three() { Hold<T> h(5); return h.t.v + h.n; }
    int four(const T &o) { T c(o); return c.v; }
};

template <class T> struct Plain {
    int twice(int a) { T x(a); T y(x); return x.v + y.v; }
};

int main() {
    lfWatch();
    K k(3);
    Box<K> b;
    b.p_ = &k;
    printf("%d\n", b.one());
    printf("%d\n", b.two(7));
    printf("%d\n", b.three());
    printf("%d\n", b.four(k));
    Plain<P> q;
    printf("%d\n", q.twice(4));
    return 0;
}
