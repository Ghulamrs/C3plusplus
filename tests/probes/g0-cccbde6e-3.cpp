#include <cstdio>
int dtor = 0;
struct Pod { int a, b; ~Pod() { dtor++; } };
struct Arr { int a[4]; Pod p; ~Arr() { dtor += 10; } };
struct Ref { int &r; int v; Ref() : r(v), v(9) {} ~Ref() { dtor += 100; } };
struct Cm { const int k; int v; Cm() : k(4), v(0) {} ~Cm() {} };
struct Priv { int v; ~Priv() {} static Priv *make(); Priv() : v(77) {} };
template <class T> T *fresh() { return new T(); }
template <class T> T *freshBrace() { return new T{}; }
template <class T> T *freshNone() { T *p = new T; return p; }
template <class T> const T *freshConst() { return new const T(); }
Priv *Priv::make() { return fresh<Priv>(); }
int main() {
    Arr *a = fresh<Arr>();
    Ref *r = fresh<Ref>();
    Cm *c = fresh<Cm>();
    Priv *p = Priv::make();
    Pod *b = freshBrace<Pod>();
    Ref *n = freshNone<Ref>();
    const Pod *k = freshConst<Pod>();
    int *i = fresh<int>();
    double *d = freshBrace<double>();
    printf("%d %d %d %d %d %d %d %d %d %d %d %g\n", a->a[3], a->p.b, r->r, c->k, c->v, p->v, b->a, b->b, n->r, k->a + k->b, *i, *d);
    delete a; delete r; delete c; delete p; delete b; delete n; delete k; delete i; delete d;
    printf("%d\n", dtor);
    return 0;
}
