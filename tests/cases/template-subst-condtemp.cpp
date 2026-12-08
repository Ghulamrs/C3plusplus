// R5: `c ? a : b` whose condition builds a class temporary - built whatever arm is taken, so made with no guard; a
// temporary built inside an arm still replays by name. On the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct L { int v; L(); L(int n); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(int n) : v(n) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

static bool two(const L &l) { return l.v == 2; }
static L mk(int n) { return L(n); }

// `t_.find(k) == t_.end()`: two class prvalues compared by the iterator's member operator== (include/unordered_map's count).
struct It { const int *p; bool operator==(const It &o) const { return p == o.p; } };
struct Tab {
    int x[3];
    It find(int k) const { It i; i.p = x + 3; for (int q = 0; q < 3; q++) if (x[q] == k) { i.p = x + q; break; } return i; }
    It end() const { It i; i.p = x + 3; return i; }
};
template <class T> struct Map {
    T t_;
    int count(int k) const { return t_.find(k) == t_.end() ? 0 : 1; }
};

template <class T> struct Box {
    T a_;
    int b_, c_;
    int byArg(int n) const { return two(T(n)) ? b_ : c_; }
    int byCall(int n) const { return mk(n).v == 2 ? b_ : c_; }
    int arm(bool c) const { return c ? a_.v : T(5).v; }
};

int main() {
    lfWatch();
    {
        Box<L> bx;
        bx.a_.v = 3; bx.b_ = 10; bx.c_ = 20;
        printf("%d %d %d %d\n", bx.byArg(2), bx.byArg(3), bx.byCall(2), bx.byCall(4));
        printf("%d %d\n", bx.arm(true), bx.arm(false));
    }
    Map<Tab> m;
    m.t_.x[0] = 4; m.t_.x[1] = 5; m.t_.x[2] = 6;
    printf("%d %d %d\n", m.count(5), m.count(7), m.count(4));
    return 0;
}
