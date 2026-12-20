#include <cstdio>
struct Pod { int a, b; };
struct Box { int v; Box() : v(3) {} Box(int x) : v(x) {} Box(const Box &o) : v(o.v + 1) {} ~Box() {} };
template <class T> const T *freshConst() { return new const T(); }
template <class T> const T *copyConst(const T &v) { return new const T(v); }
template <class T, class A> const T *fromConst(A a) { const T *p = new const T(a); return p; }
int main() {
    const Pod *k = freshConst<Pod>();
    const Box *b = freshConst<Box>();
    const Box *c = copyConst(*b);
    const Box *d = fromConst<Box, int>(9);
    const int *i = freshConst<int>();
    const double *e = copyConst(2.5);
    printf("%d %d %d %d %d %g\n", k->a + k->b, b->v, c->v, d->v, *i, *e);
    delete k; delete b; delete c; delete d; delete i; delete e;
    return 0;
}
