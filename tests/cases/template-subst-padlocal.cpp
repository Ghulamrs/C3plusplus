// R5-e: a class local over the parameters whose bound class has a destructor, where the read laid no pads: the made body
// takes the pads and the return's slot the replay keeps across the destructor - early returns, nested scopes (ledger 0).
#include "lifetime.h"

struct K { int v; K(int a); K(const K &o); ~K(); };
K::K(int a) : v(a) { lfBuilt(this, "K"); }
K::K(const K &o) : v(o.v + 10) { lfBuilt(this, "K"); }
K::~K() { lfGone(this, "K"); }

template <class T> int early(int a) {
    T x(a);
    if (a > 5) return x.v * 2;
    { T y(x); if (a > 2) return y.v + 1; }
    return x.v;
}

template <class T> int after(int a) {
    int r = a;
    { T x(a); r += x.v; }
    return r;
}

template <class T> struct Box {
    int n;
    int get(int a) { T x(a + n); return x.v; }
};

int main() {
    lfWatch();
    printf("%d %d %d\n", early<K>(7), early<K>(3), early<K>(1));
    printf("%d\n", after<K>(4));
    Box<K> b;
    b.n = 2;
    printf("%d\n", b.get(5));
    return 0;
}
