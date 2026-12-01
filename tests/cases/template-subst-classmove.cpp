// R5-d: `p[i] = std::move(p[j])` over a bound class's objects, as <vector>'s erase shifts them - the move assignment where
// the class declares one, its copy assignment where it declares only that, its bytes where it declares neither.
#include "lifetime.h"
#include <utility>

struct P { int a; int b; };

struct C { int v; C(); C &operator=(const C &o); };
C::C() : v(0) {}
C &C::operator=(const C &o) { printf("C= %d <- %d\n", v, o.v); v = o.v; return *this; }

struct M { int v; M(); M(const M &o); M &operator=(const M &o); M &operator=(M &&o); ~M(); };
M::M() : v(0) { lfBuilt(this, "M"); }
M::M(const M &o) : v(o.v) { lfBuilt(this, "M"); }
M &M::operator=(const M &o) { printf("M= %d <- %d\n", v, o.v); v = o.v; return *this; }
M &M::operator=(M &&o) { printf("M=&& %d <- %d\n", v, o.v); v = o.v; o.v = -1; return *this; }
M::~M() { lfGone(this, "M"); }

template <class T> struct Row {
    T *p_;
    int n_;
    void erase(int at) { for (int i = at; i + 1 < n_; i++) p_[i] = std::move(p_[i + 1]); n_--; }
    void take(T &a, T &b) { a = std::move(b); }
};

int main() {
    lfWatch();
    P ps[3];
    for (int i = 0; i < 3; i++) { ps[i].a = i; ps[i].b = 10 * i; }
    Row<P> rp;
    rp.p_ = ps; rp.n_ = 3;
    rp.erase(0);
    printf("%d %d %d %d\n", ps[0].a, ps[0].b, ps[1].a, ps[1].b);
    C cs[3];
    for (int i = 0; i < 3; i++) cs[i].v = i + 1;
    Row<C> rc;
    rc.p_ = cs; rc.n_ = 3;
    rc.erase(1);
    rc.take(cs[0], cs[2]);
    printf("%d %d %d\n", cs[0].v, cs[1].v, cs[2].v);
    {
        M ms[3];
        for (int i = 0; i < 3; i++) ms[i].v = i + 5;
        Row<M> rm;
        rm.p_ = ms; rm.n_ = 3;
        rm.erase(0);
        rm.take(ms[2], ms[0]);
        printf("%d %d %d\n", ms[0].v, ms[1].v, ms[2].v);
    }
    return 0;
}
