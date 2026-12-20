#include <cstdio>
#include <new>
int dtors = 0;
struct Pod { int a, b; ~Pod() { dtors++; } };
struct Box { int v; Box() : v(3) {} ~Box() { dtors += 10; } };
template <class T> T *fresh() { return new T(); }
template <class T> T *placed(void *p) { return new (p) T(); }
template <class T> const T *placedC(void *p) { return new (p) const T(); }
template <class T> struct H { typedef const T ct; static ct *make() { return new ct(); } static T *plain() { return new T(); } };
int main() {
    const Pod *a = fresh<const Pod>();
    const Box *b = fresh<const Box>();
    alignas(8) char buf1[sizeof(Pod)], buf2[sizeof(Box)];
    const Pod *c = placed<const Pod>(buf1);
    const Box *d = placedC<Box>(buf2);
    const Pod *e = H<Pod>::make();
    const Box *f = H<const Box>::plain();
    printf("%d %d %d %d %d %d\n", a->a + a->b, b->v, c->a, d->v, e->b, f->v);
    delete a; delete b; c->~Pod(); d->~Box(); delete e; delete f;
    printf("%d\n", dtors);
    return 0;
}
