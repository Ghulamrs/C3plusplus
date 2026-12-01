// R5-i: `new (a) T(v)` in a class template's members where the read typed the address dependent (`items_ + size_`,
// `at + i`, `end - 1`): made under the binding as the reserved placement form where T is a scalar; replayed where T is
// a class (L on the ledger), destroyed by `p->~T()`; the ledger balances. The placement pair is declared here, as <new> has it.
#include "lifetime.h"

inline void *operator new(decltype(sizeof 0), void *where) throw() { return where; }

struct L { int v; L(int x); L(const L &o); ~L(); };
L::L(int x) : v(x) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> struct Vec {
    T *items_;
    unsigned size_;
    void init(T *store) { items_ = store; size_ = 0; }
    void push(const T &v) { new (items_ + size_) T(v); size_++; }
    void fill(T *at, int n, const T &v) { for (int i = 0; i < n; i++) new (at + i) T(v); }
    void last(T *end, const T &v) { new (end - 1) T(v); }
    void zero(T *at) { new (at) T(); }
    void destroy(T *p) { p->~T(); }
};

int main() {
    lfWatch();
    int ints[6] = { 0, 0, 0, 0, 0, 0 };
    Vec<int> vi;
    vi.init(ints);
    vi.push(3), vi.push(4);
    vi.fill(ints + 2, 2, 9);
    vi.last(ints + 6, 7);
    printf("%d %d %d %d %d %d %u\n", ints[0], ints[1], ints[2], ints[3], ints[4], ints[5], vi.size_);
    double ds[2] = { 1.5, 1.5 };
    Vec<double> vd;
    vd.init(ds);
    vd.zero(ds + 1);
    vd.push(2.5);
    printf("%.1f %.1f\n", ds[0], ds[1]);
    const char *ss[2] = { 0, 0 };
    Vec<const char *> vs;
    vs.init(ss);
    const char *hi = "hi", *yo = "yo";
    vs.push(hi);
    vs.last(ss + 2, yo);
    printf("%s %s\n", ss[0], ss[1]);
    static double raw[4];
    L *ls = reinterpret_cast<L *>(raw);
    Vec<L> vl;
    vl.init(ls);
    vl.push(L(5));
    vl.fill(ls + 1, 2, L(6));
    printf("%d %d %d\n", ls[0].v, ls[1].v, ls[2].v);
    for (int i = 0; i < 3; i++) vl.destroy(ls + i);
    return 0;
}
