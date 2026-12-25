// cx-m87au: `a = T();` in a made body, T bound to a class - the value-initialised temporary assigned by the class's move
// assignment, its copy assignment where it declares no move, or its bytes; the left a name, a member, `*p`.
#include <stdio.h>

struct Plain { int a; double b; };
struct Kept { int n; Kept(); Kept &operator=(const Kept &o); };
Kept::Kept() : n(4) {}
Kept &Kept::operator=(const Kept &o) { n = o.n + 1; printf("copy=\n"); return *this; }
struct Moved { int n; Moved(); Moved &operator=(const Moved &o); Moved &operator=(Moved &&o); };
Moved::Moved() : n(6) {}
Moved &Moved::operator=(const Moved &o) { n = o.n + 10; printf("copy=\n"); return *this; }
Moved &Moved::operator=(Moved &&o) { n = o.n + 20; printf("move=\n"); return *this; }

template <class T> struct Box {
    T held;
    void reset() { held = T(); }
    void through(T *p) { *p = T(); }
};
template <class T> void clear(T &t) { t = T(); }
template <class T> int local() { T x; x.n = 1; x = T(); return x.n; }

int main() {
    Plain p = { 3, 1.5 };
    clear(p);
    printf("%d %g\n", p.a, p.b);
    Box<Plain> bp = { { 8, 2.5 } };
    bp.reset();
    p.a = 9;
    bp.through(&p);
    printf("%d %g %d\n", bp.held.a, bp.held.b, p.a);
    Kept k;
    clear(k);
    Box<Kept> bk;
    bk.reset();
    bk.through(&k);
    printf("%d %d %d\n", k.n, bk.held.n, local<Kept>());
    Moved m;
    clear(m);
    Box<Moved> bm;
    bm.reset();
    bm.through(&m);
    printf("%d %d %d\n", m.n, bm.held.n, local<Moved>());
    return 0;
}
