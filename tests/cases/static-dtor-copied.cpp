// A static object with a destructor and no constructor, copied from another, from a call or from `A()`: once destroyed.
#include "lifetime.h"
struct Watch { Watch() { atexit(lfReport); } } watch;
struct A { int k; ~A() { printf("~A %d\n", k); lfGone(this, "A"); } };
void mark(const A &a) { lfBuilt(&a, "A"); }
A give(int n) { A a = { n }; return a; }
A src = { 1 };
A copied = src;
A valued = A();
A called = give(4);
A &ref() { return src; }
A fromref = ref();
int main() {
    printf("%d %d\n", valued.k, fromref.k);
    src.k = 9;
    valued.k = 3;
    fromref.k = 5;
    static A lc = src;
    static A lcall = give(6);
    static A lval = A();
    mark(src); mark(copied); mark(valued); mark(called); mark(fromref); mark(lc); mark(lcall); mark(lval);
    lval.k += 7;
    printf("%d %d %d %d %d\n", copied.k, called.k, fromref.k, lc.k, lcall.k);
    return 0;
}
