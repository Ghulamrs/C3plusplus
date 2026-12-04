// R5 step 32: a local or a parameter of a class the read named itself (`L l;`, `L x`), in a member under a class binding
// (T = C): its constructor and destructor are the read's, made as they are where no class is bound.
#include "lifetime.h"

struct C { int v; C(); };
C::C() : v(4) {}

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(1) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v + 10) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> struct Box {
    T *p_;
    int tally() { L l; l.v = p_->v; return l.v + 1; }
    int twice() { L a; L b(a); return a.v + b.v; }
    int take(L x) { return x.v + p_->v; }
    int many() { L ls[3]; int s = 0; for (int i = 0; i < 3; i++) s += ls[i].v; return s; }
};

int main() {
    lfWatch();
    C c;
    Box<C> b;
    b.p_ = &c;
    printf("%d\n", b.tally());
    printf("%d\n", b.twice());
    {
        L l;
        printf("%d\n", b.take(l));
    }
    printf("%d\n", b.many());
    Box<int> bi;
    printf("%d\n", bi.twice());
    return 0;
}
