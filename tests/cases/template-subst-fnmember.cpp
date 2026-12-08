// R5 (m8r5e16): `o.fp(x)` over a bound class whose data member points to a function - std::function's copy constructor's
// `o.manage_(op, o.target_)` - called through the pointer with no member chosen: alone, through `->`, and as a conditional's arm.
#include "lifetime.h"

enum Op { opClone, opDrop };
static int calls_;
static void *twice(Op op, void *p) { calls_ += op == opClone ? 1 : 10; return p; }
static int add(int a, int b) { return a + b; }

template <class R, class A> struct Fn {
    R (*call_)(A, A);
    void *(*manage_)(Op, void *);
    void *target_;
    Fn(R (*c)(A, A), void *t) : call_(c), manage_(&twice), target_(t) {}
    Fn(const Fn &o) : call_(o.call_), manage_(o.manage_), target_(o.manage_ ? o.manage_(opClone, o.target_) : 0) {}
    R run(const Fn &o, A a, A b) const { return o.call_(a, b); }
    void drop(Fn *o) { o->manage_(opDrop, o->target_); }
};

int main() {
    lfWatch();
    int x = 3;
    Fn<int, int> f(&add, &x);
    Fn<int, int> g(f);
    printf("%d %d %d\n", g.run(f, 2, 5), *static_cast<int *>(g.target_), calls_);
    g.drop(&f);
    printf("%d\n", calls_);
    return 0;
}
