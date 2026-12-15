#include <utility>
#include <stdio.h>
struct Box { int v; Box() : v(3) {} explicit Box(int x) : v(x) {} ~Box() { printf("box %d\n", v); } };
struct Pod { int a, b; ~Pod() { printf("pod %d %d\n", a, b); } };
struct Bad { int v; Bad() : v(0) { throw 7; } ~Bad() { printf("never\n"); } };
template <class T> T *fresh() { return new T(); }
template <class T, class... A> T *built(A &&...args) { return new T(std::forward<A>(args)...); }
int main() {
    Box *a = fresh<Box>();
    Pod *b = fresh<Pod>();
    Box *c = built<Box>();
    Box *d = built<Box>(5);
    Pod *e = built<Pod>();
    printf("%d %d %d %d %d %d %d\n", a->v, b->a, b->b, c->v, d->v, e->a, e->b);
    delete a; delete b; delete c; delete d; delete e;
    try { built<Bad>(); } catch (int x) { printf("caught %d\n", x); }
    try { fresh<Bad>(); } catch (int x) { printf("caught %d\n", x); }
    return 0;
}
