// R5: a dependent-name call the definition found as a member, returning an lvalue reference - to the bound
// type (a scalar, then a class with a destructor), to a plain class, and a const one from a const body. The ledger balances.
#include "lifetime.h"

struct D { int v; D(int x); D(const D &o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }
static bool operator<(const D &a, const D &b) { return a.v < b.v; }
static int valueOf(const D &d) { return d.v; }
static int valueOf(int i) { return i; }

struct Span { int lo; int hi; };

template <class V> struct Pair2 {
    V a;
    V b;
    Span span_;
    int hits_;
    Pair2(const V &x, const V &y) : a(x), b(y), hits_(0) { span_.lo = 0; span_.hi = 0; }
    V &smaller(const V &x) { hits_++; return x < a ? a : b; }
    const V &larger(const V &x) const { return a < x ? b : a; }
    Span &spanOf(const V &x) { span_.lo = valueOf(x); return span_; }
    int pick(const V &x) {
        V &s = smaller(x);
        int got = valueOf(s);
        spanOf(x).hi = got * 2;
        return got + spanOf(x).lo;
    }
    int peek(const V &x) const { return valueOf(larger(x)) + 1; }
    Pair2 &grow(const V &x) { b = x; hits_ += 10; return *this; }
    Pair2 &operator+=(const V &x) { return grow(x); }     // <string>'s `+=` over appendUnits: the bound class itself returned
};

int main() {
    lfWatch();
    {
        D d1(1), d2(9), d5(5);
        Pair2<D> pd(d1, d2);
        int p = pd.pick(d5);
        int q = pd.peek(d5);
        printf("%d %d %d %d %d", p, q, pd.span_.lo, pd.span_.hi, pd.hits_);
        (pd += d5) += d1;
        printf(" %d %d\n", pd.b.v, pd.hits_);
    }
    Pair2<int> pi(3, 8);
    int r = pi.pick(6);
    int t = pi.peek(2);
    printf("%d %d %d %d %d", r, t, pi.span_.lo, pi.span_.hi, pi.hits_);
    (pi += 4) += 7;
    printf(" %d %d\n", pi.b, pi.hits_);
    return 0;
}
