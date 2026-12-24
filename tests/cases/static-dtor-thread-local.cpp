// [basic.start.term]/1 with thread storage: an object laid down as data is destroyed at its thread's exit.
#include "lifetime.h"
struct Watch { Watch() { atexit(lfReport); } } watch;
struct A { int k; ~A() { printf("~A %d\n", k); lfGone(this, "A"); } };
void mark(const A &a) { lfBuilt(&a, "A"); }
thread_local A one = { 1 };
static thread_local A two = { 2 };
thread_local A zero;
struct H { static thread_local A s; };
thread_local A H::s = { 3 };
thread_local A arr[2] = { { 4 }, { 5 } };
int local(bool first) {
    static thread_local A l = { 6 };
    if (first) mark(l);
    return l.k;
}
int main() {
    mark(one); mark(two); mark(zero); mark(H::s); mark(arr[0]); mark(arr[1]);
    printf("%d %d %d %d\n", one.k, two.k, H::s.k, arr[1].k);
    zero.k = 8;
    const int a = local(true), b = local(false);
    printf("%d %d\n", a, b);
    return 0;
}
