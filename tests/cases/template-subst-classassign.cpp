// R5-d: `a = b` over a bound class's objects - a name, a reference, `*p` and `p[i]` - by the class's own operator= (one that
// counts, one over the ledger) or by its bytes (a class with none), as the replay's assignValue assigns them.
#include "lifetime.h"

struct P { int a; int b; };

struct C { int v; C(); C &operator=(const C &o); };
C::C() : v(0) {}
C &C::operator=(const C &o) { printf("C= %d <- %d\n", v, o.v); v = o.v; return *this; }

struct L { int v; L(); L(const L &o); L &operator=(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L &L::operator=(const L &o) { v = o.v + 100; return *this; }
L::~L() { lfGone(this, "L"); }

template <class T> struct Store {
    T *p_;
    void set(int i, const T &x) { p_[i] = x; }
    void first(const T &x) { *p_ = x; }
    void copy(T &a, const T &b) { a = b; }
    void shift() { p_[0] = p_[1]; }
};

int main() {
    lfWatch();
    P ps[2];
    ps[0].a = 1; ps[0].b = 2; ps[1].a = 3; ps[1].b = 4;
    P pv;
    pv.a = 9; pv.b = 8;
    Store<P> sp;
    sp.p_ = ps;
    sp.set(1, pv);
    printf("%d %d\n", ps[1].a, ps[1].b);
    sp.shift();
    printf("%d %d\n", ps[0].a, ps[0].b);
    C cs[2];
    C cv;
    cv.v = 5;
    Store<C> sc;
    sc.p_ = cs;
    sc.set(1, cv);
    sc.first(cv);
    sc.copy(cs[0], cs[1]);
    sc.shift();
    printf("%d %d\n", cs[0].v, cs[1].v);
    {
        L ls[2];
        L lv;
        lv.v = 7;
        Store<L> sl;
        sl.p_ = ls;
        sl.set(1, lv);
        sl.first(lv);
        sl.copy(lv, ls[1]);
        sl.shift();
        printf("%d %d %d\n", ls[0].v, ls[1].v, lv.v);
    }
    return 0;
}
