#include <cstdio>
static int ctorI, ctorD, ctorP, ctorDef, dtors;
struct Group {
    int n;
    Group() : n(-1) { ctorDef++; }
    Group(int k) : n(k) { ctorI++; }
    Group(double d) : n((int)(d * 10)) { ctorD++; }
    Group(const char *p) : n(p[0]) { ctorP++; }
    Group(int a, int b, int c = 100) : n(a + b + c) { ctorI += 10; }
    ~Group() { dtors++; }
};
struct Pod { int a; double b; char c[5]; };
struct Vb { virtual ~Vb() {} virtual int id() const { return 1; } };
struct Vd : Vb { int extra; Vd(int e = 4) : extra(e) {} int id() const { return 2 + extra; } };
template <class T> int build(T k) {
    Group *a = new Group(k);
    Group *b = new Group();
    Group *c = new Group;
    Group *d = new Group(1, (int)sizeof(T));
    Group *e = new Group(k + k);
    int r = a->n + b->n * 10 + c->n * 100 + d->n * 1000 + e->n * 100000;
    delete a; delete b; delete c; delete d; delete e;
    return r;
}
template <class T> int pods(T k) {
    Pod *p = new Pod();
    Vb *v = new Vd();
    Vb *w = new Vd((int)k);
    const Group *g = new const Group(7);
    int r = p->a + (int)p->b + p->c[4] + v->id() * 10 + w->id() * 100 + g->n * 10000;
    delete p; delete v; delete w; delete g;
    return r;
}
int main() {
    int a = build(3), b = build(1.5), c = build('A');
    std::printf("%d %d %d i%d d%d p%d def%d dt%d\n", a, b, c, ctorI, ctorD, ctorP, ctorDef, dtors);
    std::printf("%d %d\n", pods(5L), pods((short)2));
    return 0;
}
