#include <cstdio>
#include <utility>
int ctor = 0, dtor = 0;
struct Base { int b; Base() : b(11) { ctor++; } virtual ~Base() { dtor++; } virtual int id() const { return 1; } };
struct Der : Base { int d; int id() const { return 2 + d; } };
struct Agg { int a; double x; char c[3]; ~Agg() { dtor += 100; } };
struct Mix { Agg g; int *p; long long q; ~Mix() { dtor += 1000; } };
struct Def { int v; Def(int x = 42, int y = 1) : v(x * y) { ctor += 10; } ~Def() { dtor += 10; } };
struct Dfl { int v; int w; Dfl() = default; ~Dfl() { dtor += 10000; } };
template <class T> T *fresh() { return new T(); }
template <class T, class... A> T *built(A &&...args) { return new T(std::forward<A>(args)...); }
template <class T> struct Maker { T *one() const { return new T(); } template <class U> U *other() { return new U(); } };
int main() {
    Der *d = fresh<Der>();
    Agg *a = fresh<Agg>();
    Mix *m = built<Mix>();
    Def *f = fresh<Def>();
    Def *f2 = built<Def>(3);
    Dfl *l = Maker<Dfl>().one();
    Maker<int> mi;
    Dfl *l2 = mi.other<Dfl>();
    Base *b = built<Der>();
    printf("%d %d %d %g %d %d %d %lld %d %d\n", d->b, d->d, a->a, a->x, a->c[2], m->g.a, m->p == 0, m->q, f->v, f2->v);
    printf("%d %d %d %d %d %d\n", l->v, l->w, l2->v, l2->w, b->id(), d->id());
    delete d; delete a; delete m; delete f; delete f2; delete l; delete l2; delete b;
    printf("%d %d\n", ctor, dtor);
    return 0;
}
