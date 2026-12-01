// R5-m: a class template's constructors whose mem-initialisers name class members - by a constructor of one or two
// arguments, from a parameter by its copy constructor, a plain class copied - made under the class's binding, written out
// of declaration order and built in it; a later member's constructor throws, the members built before it are destroyed.
#include "lifetime.h"

struct L {
    int v;
    L(int x);
    L(int x, int y);
    L(const L &o);
    ~L();
};
L::L(int x) : v(x) { lfBuilt(this, "L"); printf("L(%d)\n", v); }
L::L(int x, int y) : v(x * 10 + y) { lfBuilt(this, "L"); printf("L(%d,%d)\n", x, y); }
L::L(const L &o) : v(o.v + 100) { lfBuilt(this, "L"); printf("L copy %d\n", v); }
L::~L() { lfGone(this, "L"); printf("~L %d\n", v); }

struct Plain { int a; int b; };

struct Boom {
    int v;
    Boom(int x);
    ~Boom();
};
Boom::Boom(int x) : v(x) { if (x < 0) throw x; lfBuilt(this, "Boom"); }
Boom::~Boom() { lfGone(this, "Boom"); }

template <class T> struct Holder {
    L first;
    T n;
    L second;
    Plain p;
    Holder(T k, const L &from, const Plain &q) : second(from), p(q), n(k), first(k, 2) {}
    explicit Holder(T k) : second(k), n(k), first(k) { p.a = 0; p.b = 0; }
    T sum() const { return first.v + second.v + n + p.a + p.b; }
};

// A member class with no destructor: its constructor is made with no landing pad (one with a destructor guards, and replays).
struct K {
    int v;
    K(int x);
    K(int x, int y);
    K(const K &o);
};
K::K(int x) : v(x) { printf("K(%d)\n", v); }
K::K(int x, int y) : v(x * 10 + y) { printf("K(%d,%d)\n", x, y); }
K::K(const K &o) : v(o.v + 100) { printf("K copy %d\n", v); }

template <class T> struct Made {
    K a;
    T n;
    K b;
    Plain p;
    K c;
    Made(T k, const K &from, const Plain &q) : c(from), b(k), p(q), n(k + 1), a(k, 1) {}
    T sum() const { return a.v + n + b.v + p.a + p.b + c.v; }
};

template <class T> struct Guarded {
    L built;
    T mid;
    Boom later;
    Guarded(T v) : later(v), mid(v), built(7) {}
};

int main() {
    lfWatch();
    {
        L outer(5);
        Plain q = { 1, 2 };
        Holder<int> h(3, outer, q);
        printf("%d %d %d %d %d\n", h.first.v, h.n, h.second.v, h.p.a, h.p.b);
        Holder<int> k(4);
        printf("%d\n", k.sum());
        K from(9);
        Made<int> m(2, from, q);
        printf("%d %d %d %d\n", m.a.v, m.b.v, m.c.v, m.sum());
    }
    {
        Guarded<int> g(1);
        printf("%d %d\n", g.mid, g.later.v);
    }
    try {
        Guarded<int> h(-1);
        printf("not reached %d\n", h.mid);
    } catch (int e) {
        printf("caught %d\n", e);
    }
    return 0;
}
