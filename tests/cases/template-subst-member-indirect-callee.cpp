// R5-c step 19, widened: a call through a pointer-to-function data member reached by `p->m`, `(*p).m`, `o.c.m` or
// `f()->m` of a non-dependent class, in a class template whose leading member's size is the binding's - each object read once.
#include <stdio.h>

struct Count {
    long n;
    void (*destroy)(const void *);
    const void *object;
};
struct Pair {
    Count c;
    Count *p;
};

static int gone = 0, picked = 0;
static void drop(const void *o) { gone += o != 0 ? 10 : 1; }
static Count *pick(Count *c) { picked++; return c; }

template <class T> struct Holder {
    T tag_[3];
    Count *n_;
    Pair pair_;
    void release() {
        n_->destroy(n_->object);
        (*n_).destroy(0);
        pair_.c.destroy(&pair_);
        pair_.p->destroy(0);
        pick(n_)->destroy(n_);
    }
};

int main() {
    Count c;
    c.n = 1;
    c.destroy = drop;
    c.object = &c;
    Holder<char> a;
    a.n_ = &c, a.pair_.c = c, a.pair_.p = &c;
    a.release();
    Holder<long long> b;
    b.n_ = &c, b.pair_.c = c, b.pair_.p = &c;
    b.release();
    printf("%d %d\n", gone, picked);
    return 0;
}
