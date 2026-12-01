// R5-f, second step: a class template's member calling its own member by name with a type-dependent argument, the callee
// returning a class by value - discarded (destroyed at the statement's end), a member read off it, a local built from it, the
// bound class itself, a class with no destructor - made from the read under -templates=subst, on the ledger.
#include "lifetime.h"

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v + 10) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

struct P { int a; int b; };

template <class T> struct Maker {
    int k;
    T copyOf(const T &x) const { T r; r.v = x.v + k; return r; }
    Maker with(const T &x) const { Maker m; m.k = k + x.v; return m; }
    int use(const T &x) const {
        copyOf(x);
        int a = copyOf(x).v;
        T c = copyOf(x);
        return a + c.v;
    }
    int chain(const T &x) const { return with(x).k; }
    void drop(const T &x) const { copyOf(x); }
};

template <class T> struct Plain {
    P swapped(const T &x) const { P r; r.a = x.b; r.b = x.a; return r; }
    int sum(const T &x) const { P q = swapped(x); return q.a * 10 + swapped(x).b; }
    int first(const T &x) const { P q = swapped(x); return q.a; }
};

int main() {
    lfWatch();
    {
        Maker<L> m;
        m.k = 1;
        L x;
        x.v = 2;
        printf("%d\n", m.use(x));
        printf("%d\n", m.chain(x));
        m.drop(x);
    }
    Plain<P> q;
    P p;
    p.a = 1;
    p.b = 2;
    printf("%d %d\n", q.sum(p), q.first(p));
    return 0;
}
