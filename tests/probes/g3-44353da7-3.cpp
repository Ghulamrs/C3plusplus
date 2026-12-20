#include <cstdio>
int dt = 0;
struct D { int v; D() : v(1) {} virtual ~D() { dt += v; } };
struct E : D { ~E() { dt += 100; } };
template <class T> struct Opt {
    union { T val; char raw[sizeof(T)]; }; 
};
template <class T> struct Cell {
    T *p;
    T &get() { return *p; }
    T &&move() { return static_cast<T &&>(*p); }
    T *operator->() { return p; }
    T &operator*() { return *p; }
    void kill() { get().~T(); }
    void killStar() { (**this).~T(); }
    void killMove() { move().~T(); }
};
template <class T> void destroy(T &t) { t.~T(); }
template <class T> void destroyAt(T *t) { t->~T(); }
typedef int Int;
int main() {
    int i = 7; double d = 2.5; void *vp = &i; Int j = 9;
    Cell<int> ci = { &i }; ci.kill(); ci.killStar(); ci.killMove();
    Cell<double> cd = { &d }; cd.kill(); cd.killMove();
    Cell<void *> cv = { &vp }; cv.kill(); cv.killStar();
    destroy(i); destroy(d); destroyAt(&vp); destroy(j);
    j.~Int();
    E *e = new E; D *b = e;
    Cell<D> cb = { b }; cb.kill();
    int first = dt;
    E *e2 = new E; Cell<D> c2 = { e2 }; c2.kill();
    D *e3 = new E; destroy(*e3); D *e4 = new D; destroyAt(e4);
    std::printf("%d %g %d %d %d %d\n", i, d, vp == &i, j, first, dt);
    return 0;
}
