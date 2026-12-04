// R5 step 33: a member made from its read whose read has landing pads - a destructible local beside a call that may throw,
// a try in the body, a dynamic exception specification - under a class binding (T = C); the throw unwinds through the made body.
#include "lifetime.h"

struct C { int v; C(); };
C::C() : v(4) {}

struct L { int v; L(); ~L(); };
L::L() : v(1) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

int boom(int v) {
    if (v > 3) throw v;
    return v;
}

template <class T> struct Box {
    T *p_;
    int through() { L l; int v = p_->v; l.v = boom(v); return l.v; }
    int caught() { L l; int v = p_->v + l.v; try { return boom(v); } catch (int e) { return e + 100; } }
    int listed() throw(int) { L l; int v = p_->v - 3; return boom(v) + l.v; }
};

int main() {
    lfWatch();
    C c;
    Box<C> b;
    b.p_ = &c;
    try { printf("%d\n", b.through()); } catch (int e) { printf("threw %d\n", e); }
    printf("%d\n", b.caught());
    printf("%d\n", b.listed());
    c.v = 2;
    printf("%d\n", b.through());
    return 0;
}
