// R5-f: `return e;` over a bound class's object - by reference to its class (`p[i]`, `*p`, `*this`, a reference), nothing
// copied; by value (NRVO, a temporary, a copy of `p[i]`) built in the caller's object by buildReturned's forms, on the ledger.
#include "lifetime.h"

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v + 10) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

struct P { int a; int b; };

template <class T> struct Box {
    T *p_;
    int n_;
    T &at(int i) { return p_[i]; }
    const T &front() const { return *p_; }
    T &pass(T &x) { return x; }
    Box &self() { n_++; return *this; }
    T copyAt(int i) { return p_[i]; }
    T named() { T t; t.v = 3; return t; }
    T fresh() { return T(); }
};

template <class T> struct Plain {
    T *p_;
    T &at(int i) { return p_[i]; }
    const T &back() const { return p_[1]; }
};

int main() {
    lfWatch();
    {
        L ls[2];
        ls[0].v = 1;
        ls[1].v = 2;
        Box<L> b;
        b.p_ = ls;
        b.n_ = 0;
        b.at(1).v += 5;
        printf("%d %d %d\n", b.at(0).v, b.at(1).v, b.front().v);
        printf("%d\n", b.pass(ls[0]).v);
        printf("%d\n", b.self().self().n_);
        L c = b.copyAt(1);
        L d = b.named();
        L e = b.fresh();
        printf("%d %d %d\n", c.v, d.v, e.v);
    }
    P ps[2];
    ps[0].a = 1; ps[0].b = 2; ps[1].a = 3; ps[1].b = 4;
    Plain<P> q;
    q.p_ = ps;
    q.at(0).a = 9;
    printf("%d %d %d\n", ps[0].a, q.back().a, q.back().b);
    return 0;
}
