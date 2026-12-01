// R5-m: a class template's constructors whose mem-initialisers name scalar members - from a parameter, from a call, `m()` -
// made under the class's binding; written out of declaration order and built in it; a throw in a later member's
// initialiser destroys the class member built before it, and the ledger balances.
#include "lifetime.h"

struct L { int v; L(); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

static int trace(int what, int v) { printf("init %d %d\n", what, v); return v; }
static int boom(int v) { if (v < 0) throw v; return v; }

template <class T> struct Pair {
    T a;
    int n;
    T *p;
    Pair(T x, int k) : p(0), n(trace(1, k)), a(x) {}
    Pair() : a(), n(), p() {}
    T sum() const { return a + n; }
};

template <class T> struct Guarded {
    int first;
    L held;
    T last;
    Guarded(int f, T v) : first(trace(2, f)), last(v + boom(f)) {}
    ~Guarded() { printf("~Guarded %d\n", first); }
};

int main() {
    lfWatch();
    Pair<int> pi(3, 4);
    printf("%d %d %d\n", pi.a, pi.n, pi.p == 0);
    Pair<double> pd(1.5, 2);
    printf("%.1f\n", pd.sum());
    Pair<int> z;
    printf("%d %d %d\n", z.a, z.n, z.p == 0);
    {
        Guarded<int> g(1, 2);
        printf("%d %d\n", g.first, g.last);
    }
    try {
        Guarded<int> h(-1, 2);
        printf("not reached %d\n", h.first);
    } catch (int e) {
        printf("caught %d\n", e);
    }
    return 0;
}
