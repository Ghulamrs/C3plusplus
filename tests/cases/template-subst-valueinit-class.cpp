// R5-b: `T()` of a class in a body made under the binding ([dcl.init]/8) - a user-provided default constructor called,
// an implicit non-trivial one zeroed then called, a plain class zeroed; a class with a destructor replays (the ledger).
#define LF_BALANCE_ONLY     // the copies elided are the compiler's choice: clang 3, cxx3 4
#include "lifetime.h"

struct Plain { int a; double b; };
struct Counter { int n; int step; Counter(); };
Counter::Counter() : n(7), step(2) {}
struct Holder { Counter c; int extra; };     // an implicit default constructor that builds c: extra is zeroed first
struct Tracked { int v; Tracked(); Tracked(const Tracked &o); ~Tracked(); };
Tracked::Tracked() : v(3) { lfBuilt(this, "Tracked"); }
Tracked::Tracked(const Tracked &o) : v(o.v) { lfBuilt(this, "Tracked"); }
Tracked::~Tracked() { lfGone(this, "Tracked"); }

template <class T> T fresh() { return T(); }
template <class T> T local() { T x = T(); return x; }
template <class T> int stepOf(const T &t) { return t.step; }
template <class T> int stepped() { return stepOf(T()); }
template <class T> void discard() { T(); }

int main() {
    Plain p = fresh<Plain>();
    Plain q = local<Plain>();
    Counter c = fresh<Counter>();
    Counter d = local<Counter>();
    Holder h = fresh<Holder>();
    printf("%d %g %d %g\n", p.a, p.b, q.a, q.b);
    printf("%d %d %d %d\n", c.n, c.step, d.n, d.step);
    printf("%d %d %d\n", h.c.n, h.c.step, h.extra);
    printf("%d\n", stepped<Counter>());
    discard<Counter>();
    discard<Plain>();
    {
        Tracked t = fresh<Tracked>();
        Tracked u = local<Tracked>();
        discard<Tracked>();
        printf("%d %d\n", t.v, u.v);
    }
    lfReport();
    return 0;
}
