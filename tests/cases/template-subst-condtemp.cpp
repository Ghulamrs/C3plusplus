// R5: `c ? a : b` whose condition builds a class temporary - built whatever arm is taken, so made with no guard; a
// temporary built inside an arm still replays by name. On the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct L { int v; L(); L(int n); L(const L &o); ~L(); int get() const; };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(int n) : v(n) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }
int L::get() const { return v; }

template <class T> struct Box {
    T a_;
    int b_, c_;
    T make(int n) const;
    int pick() const { return make(1).get() > 0 ? b_ : c_; }
    int fresh(int n) const { return T(n).get() == 2 ? b_ : c_; }
    int arm(bool c) const { return c ? a_.get() : T(5).get(); }
};
template <class T> T Box<T>::make(int n) const { return T(n); }

int main() {
    lfWatch();
    {
        Box<L> bx;
        bx.a_.v = 3; bx.b_ = 10; bx.c_ = 20;
        printf("%d %d %d\n", bx.pick(), bx.fresh(2), bx.fresh(3));
        printf("%d %d\n", bx.arm(true), bx.arm(false));
    }
    return 0;
}
