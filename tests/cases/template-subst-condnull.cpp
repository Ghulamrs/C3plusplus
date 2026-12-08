// R5 (m8r5e18): a member's `?:` of a pointer arm and a null pointer constant ([expr.cond]/7: the pointer's type) -
// std::function's `o.manage_ ? o.manage_(op, o.target_) : 0` - the literal 0 on either side, nullptr, a const pointee.
#include "lifetime.h"

static int seen_;
static void *same(void *p) { seen_++; return p; }

template <class T> struct Box {
    T *p_;
    void *(*clone_)(void *);
    Box(T *p) : p_(p), clone_(&same) {}
    void *copied(const Box &o) const { return o.clone_ ? o.clone_(o.p_) : 0; }
    T *orNull(bool c) const { return c ? p_ : 0; }
    T *nullOr(bool c) const { return c ? 0 : p_; }
    const T *constOr(bool c, const T *q) const { return c ? q : nullptr; }
    int read(bool c) const { T *r = c ? p_ : 0; return r != 0 ? *r : -1; }
};

int main() {
    lfWatch();
    int x = 7, y = 9;
    Box<int> b(&x);
    void *c = b.copied(b);
    printf("%d %d %d\n", *static_cast<int *>(c), seen_, b.orNull(false) == 0);
    printf("%d %d %d\n", *b.orNull(true), b.nullOr(true) == 0, *b.nullOr(false));
    printf("%d %d %d %d\n", *b.constOr(true, &y), b.constOr(false, &y) == 0, b.read(true), b.read(false));
    return 0;
}
