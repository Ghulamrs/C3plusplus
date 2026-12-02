// R5-d step 5: a bound class's class-typed member as a call's argument - bound by an lvalue reference to its class it is
// reached, not copied; by value it is copied by the parameter's constructor. The ledger shows which.
#include "lifetime.h"

struct P { int a; int b; P(); P(const P &o); ~P(); };
P::P() : a(0), b(0) { lfBuilt(this, "P"); }
P::P(const P &o) : a(o.a), b(o.b) { lfBuilt(this, "P"); }
P::~P() { lfGone(this, "P"); }

void bump(P &p) { p.a += 1; }
int sum(const P &p) { return p.a + p.b; }
int byValue(P p) { return p.a * 10 + p.b; }

template <class V> struct Box {
    V held;
    V other;
    void grow() { bump(held); bump((other)); }
    int total() const { return sum(held) + sum(other); }
    int copied() const { return byValue(held); }
    void into(Box &o) { o.take(held); }
    void take(const V &v) { other.a = v.a; other.b = v.b; }
};

int main() {
    lfWatch();
    {
        Box<P> b;
        b.held.a = 1; b.held.b = 2; b.other.a = 3; b.other.b = 4;
        b.grow();
        printf("%d %d %d\n", b.held.a, b.other.a, b.total());
        printf("%d\n", b.copied());
        Box<P> c;
        b.into(c);
        printf("%d %d\n", c.other.a, c.other.b);
    }
    return 0;
}
