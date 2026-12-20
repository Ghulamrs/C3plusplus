#include <cstdio>
#include <new>
#include <cstdlib>
static int news, dels, ctors, dtors;
struct Own {
    int n;
    Own(int k) : n(k) { ctors++; if (k < 0) throw 5; }
    ~Own() { dtors++; }
    static void *operator new(std::size_t sz) { news++; return std::malloc(sz); }
    static void operator delete(void *p) { dels++; std::free(p); }
};
struct Arg { int v; Arg(int x) : v(x) {} Arg(const Arg &o) : v(o.v + 1) {} };
struct Takes { int n; Takes(Arg a) : n(a.v) {} Takes(const Arg &a, int k) : n(a.v + k) {} };
struct Inner { int a; int b; };
struct Outer { Inner in; int z; Outer(const Inner &i, int zz = 9) : in(i), z(zz) {} };
template <class T> int build(T k) {
    int r = 0;
    Own *o = new Own((int)k);
    r += o->n;
    delete o;
    try { Own *bad = new Own(-(int)k); r += bad->n; delete bad; } catch (int e) { r += e * 100; }
    char buf[sizeof(Own)];
    Own *placed = new (buf) Own(7);
    r += placed->n * 1000;
    placed->~Own();
    Arg a(1);
    Takes *t = new Takes(a);
    Takes *u = new Takes(a, (int)k);
    Takes *v = new Takes(Arg(20));
    Inner in = { 3, 4 };
    Outer *w = new Outer(in);
    int *arr = new int[3]();
    Inner *ins = new Inner[2]();
    r += t->n * 10000 + u->n * 100000 + v->n * 1000000 + w->in.b + w->z + arr[2] + ins[1].b;
    delete t; delete u; delete v; delete w; delete[] arr; delete[] ins;
    return r;
}
int main() {
    int a = build(2L);
    std::printf("%d n%d d%d c%d dt%d\n", a, news, dels, ctors, dtors);
    return 0;
}
