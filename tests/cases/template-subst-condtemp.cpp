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
    return 0;
}
