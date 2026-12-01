// R5-i: a class template's members that `new` and `delete` their T - `new T(v)`, `new T()`, `new T[n]`, `new (p) T(v)`,
// `delete p`, `delete[] p` - made under the binding where T is a scalar; replayed where T is a class (L on the ledger) and
// where its constructor throws, whose storage `new` gives back; the ledger balances.
#include <new>
#include "lifetime.h"

struct L { int v; L(int x); L(const L &o); ~L(); };
L::L(int x) : v(x) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

struct Bad { int v; Bad(int x); Bad(const Bad &o); ~Bad(); };
Bad::Bad(int x) : v(x) { if (x < 0) throw x; lfBuilt(this, "Bad"); }
Bad::Bad(const Bad &o) : v(o.v) { if (o.v > 100) throw o.v; lfBuilt(this, "Bad"); }
Bad::~Bad() { lfGone(this, "Bad"); }

template <class T> struct Box {
    T *make(const T &v) { return new T(v); }
    T *zero() { return new T(); }
    T *many(int n) { return new T[n]; }
    void put(T *at, const T &v) { new (at) T(v); }
    void drop(T *p) { delete p; }
    void dropAll(T *p) { delete[] p; }
};

int main() {
    lfWatch();
    Box<int> bi;
    int *a = bi.make(7), *z = bi.zero(), *m = bi.many(3);
    m[0] = 1, m[1] = 2, m[2] = 3;
    printf("%d %d %d\n", *a, *z, m[0] + m[1] + m[2]);
    int slot = 0;
    bi.put(&slot, 41);
    printf("%d\n", slot);
    bi.drop(a), bi.drop(z), bi.dropAll(m);
    Box<double> bd;
    double *d = bd.make(2.5);
    printf("%.1f\n", *d);
    bd.drop(d);
    Box<const char *> bs;
    const char *hi = "hi";
    const char **s = bs.make(hi);
    printf("%s\n", *s);
    bs.drop(s);
    Box<L> bl;
    L *l = bl.make(L(5));
    printf("%d\n", l->v);
    bl.drop(l);
    Box<Bad> bb;
    Bad *b = bb.make(Bad(3));
    bb.drop(b);
    try {
        Bad big(200);
        bb.make(big);
        printf("not reached\n");
    } catch (int e) {
        printf("caught %d\n", e);
    }
    return 0;
}
