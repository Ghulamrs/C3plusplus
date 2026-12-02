// R5-d step 3: `a == b`, `a < b` and `a != b` over a bound class's objects where a function template answers - deduced and
// requested as a call's (requestCall) - beside member operators, const and not; none copies an object (the ledger).
#include "lifetime.h"

template <class T> struct Box { T v; Box(); Box(const Box &o); ~Box(); };
template <class T> Box<T>::Box() : v(0) { lfBuilt(this, "Box"); }
template <class T> Box<T>::Box(const Box &o) : v(o.v) { lfBuilt(this, "Box"); }
template <class T> Box<T>::~Box() { lfGone(this, "Box"); }

template <class T> bool operator==(const Box<T> &a, const Box<T> &b) {
    printf("Box== %d %d\n", static_cast<int>(a.v), static_cast<int>(b.v));
    return a.v == b.v;
}
template <class T> bool operator<(const Box<T> &a, Box<T> &b) {
    printf("Box< %d %d\n", static_cast<int>(a.v), static_cast<int>(b.v));
    return a.v < b.v;
}
template <class T> bool operator!=(const Box<T> &a, const Box<T> &b) { return !(a == b); }

struct M { int v; M(); M(const M &o); ~M(); bool operator==(const M &o) const; bool operator<(M &o); bool operator!=(const M &o) const; };
M::M() : v(0) { lfBuilt(this, "M"); }
M::M(const M &o) : v(o.v) { lfBuilt(this, "M"); }
M::~M() { lfGone(this, "M"); }
bool M::operator==(const M &o) const { printf("M== %d %d\n", v, o.v); return v == o.v; }
bool M::operator<(M &o) { printf("M< %d %d\n", v, o.v); return v < o.v; }
bool M::operator!=(const M &o) const { printf("M!= %d %d\n", v, o.v); return v != o.v; }

template <class T> struct Seq {
    T *p_;
    bool same(int i, int j) const { return p_[i] == p_[j]; }
    bool less(int i, int j) { return p_[i] < p_[j]; }
    bool firstIs(const T &x) const { return *p_ == x; }
    bool differ(const T &a, const T &b) const { return a != b; }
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
        Box<int> b[3];
        b[0].v = 4; b[1].v = 4; b[2].v = 9;
        Seq<Box<int> > sb;
        sb.p_ = b;
        show("same01", sb.same(0, 1));
        show("same12", sb.same(1, 2));
        show("less02", sb.less(0, 2));
        show("first", sb.firstIs(b[2]));
        show("differ", sb.differ(b[0], b[2]));
        show("tally", tally(b, 3, b[0]));
        Box<char> c[2];
        c[0].v = 'a'; c[1].v = 'b';
        Seq<Box<char> > sc;
        sc.p_ = c;
        show("c same", sc.same(0, 1));
        show("c less", sc.less(0, 1));
        M m[2];
        m[0].v = 3; m[1].v = 5;
        Seq<M> sm;
        sm.p_ = m;
        show("m same", sm.same(0, 1));
        show("m less", sm.less(1, 0));
        show("m differ", sm.differ(m[0], m[1]));
    }
    return 0;
}
