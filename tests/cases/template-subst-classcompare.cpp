// R5-d: `a == b` and `a < b` over a bound class's objects - a name, a reference, `*p` and `p[i]` - by a member operator, a
// free one and a class template's member (each specialization its own), none copying the objects (the ledger).
#include "lifetime.h"

struct K { int v; K(); K(const K &o); ~K(); bool operator==(const K &o) const; };
K::K() : v(0) { lfBuilt(this, "K"); }
K::K(const K &o) : v(o.v) { lfBuilt(this, "K"); }
K::~K() { lfGone(this, "K"); }
bool K::operator==(const K &o) const { printf("K== %d %d\n", v, o.v); return v == o.v; }
bool operator<(const K &a, const K &b) { printf("K< %d %d\n", a.v, b.v); return a.v < b.v; }

template <class T> struct W {
    T v;
    bool operator==(const W &o) const { printf("W%d== %d\n", static_cast<int>(sizeof(T)), static_cast<int>(v == o.v)); return v == o.v; }
    bool operator!=(const W &o) const { return !(v == o.v); }
};

template <class T> struct Seq {
    T *p_;
    bool same(int i, int j) const { return p_[i] == p_[j]; }
    bool less(int i, int j) const { return p_[i] < p_[j]; }
    bool firstIs(const T &x) const { return *p_ == x; }
    bool equal(const T &a, const T &b) const { return a == b; }
    bool differ(T &a, T &b) const { return a != b; }
};

template <class T> int tally(const T *p, int n, const T &x) {
    int c = 0;
    for (int i = 0; i < n; i++)
        if (p[i] == x) c++;
    return c;
}

static void show(const char *what, int r) { printf("%s %d\n", what, r); }

int main() {
    lfWatch();
    {
        K ks[3];
        ks[0].v = 4; ks[1].v = 4; ks[2].v = 9;
        Seq<K> sk;
        sk.p_ = ks;
        show("same01", sk.same(0, 1));
        show("same12", sk.same(1, 2));
        show("less02", sk.less(0, 2));
        show("less20", sk.less(2, 0));
        show("first", sk.firstIs(ks[2]));
        show("equal", sk.equal(ks[0], ks[1]));
        show("tally", tally(ks, 3, ks[0]));
    }
    W<int> wi[2];
    wi[0].v = 1; wi[1].v = 1;
    W<char> wc[2];
    wc[0].v = 'a'; wc[1].v = 'b';
    Seq<W<int> > si;
    si.p_ = wi;
    Seq<W<char> > sc;
    sc.p_ = wc;
    show("wi same", si.same(0, 1));
    show("wc same", sc.same(0, 1));
    show("wi equal", si.equal(wi[0], wi[1]));
    show("wc differ", sc.differ(wc[0], wc[1]));
    show("wi tally", tally(wi, 2, wi[1]));
    show("wc tally", tally(wc, 2, wc[1]));
    return 0;
}
