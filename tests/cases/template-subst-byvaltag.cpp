// R5: a by-value parameter of a class with a destructor and a trivial copy: passed by address on Itanium, in a
// register or by address by its size on Microsoft, whose callee destroys it on every way out - made from the read.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Tag { int v; ~Tag(); };
Tag::~Tag() { lfGone(this, "Tag"); }
struct Big { long a, b, c; ~Big(); };
Big::~Big() { lfGone(this, "Big"); }

template <class T> int get(T t) { return t.v; }
template <class T> long first(T t, int k) { if (k > 0) return t.a + k; return t.b; }

int main() {
    lfWatch();
    Tag t;
    t.v = 4;
    lfBuilt(&t, "Tag");
    Big b;
    b.a = 1, b.b = 2, b.c = 3;
    lfBuilt(&b, "Big");
    printf("%d %ld %ld\n", get(t), first(b, 2), first(b, 0));
    return 0;
}
