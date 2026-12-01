// R5-m step 8: a class template with a base and a virtual function whose constructor's mem-initialisers build class members -
// the base built first by its default constructor, then the vptr stored, then the members in declaration order; a later
// member's constructor throws, and the base and the members built before it are destroyed.
#include "lifetime.h"

struct K {
    int v;
    K(int x);
    K(int x, int y);
    K(const K &o);
};
K::K(int x) : v(x) { printf("K(%d)\n", v); }
K::K(int x, int y) : v(x * 10 + y) { printf("K(%d,%d)\n", x, y); }
K::K(const K &o) : v(o.v + 100) { printf("K copy %d\n", v); }

struct L {
    int v;
    L(int x);
    ~L();
};
L::L(int x) : v(x) { if (x < 0) throw x; lfBuilt(this, "L"); printf("L(%d)\n", v); }
L::~L() { lfGone(this, "L"); printf("~L %d\n", v); }

struct Base {
    int tag;
    Base();
    virtual int kind() const;
};
Base::Base() : tag(7) { printf("Base()\n"); }
int Base::kind() const { return 1; }

struct Plain {
    int z;
    Plain();
};
Plain::Plain() : z(3) { printf("Plain()\n"); }

// A base with a vptr; the members by their constructors.
template <class T> struct Derived : Base {
    K a;
    T n;
    K b;
    Derived(T k, const K &from);
    int kind() const { return 2 + a.v + b.v + n; }
};
template <class T> Derived<T>::Derived(T k, const K &from) : b(from), a(k, 1) { n = k; }

// A vptr of its own and no base.
template <class T> struct Own {
    K a;
    T n;
    Own(T k);
    virtual int get() const { return a.v + n; }
    virtual ~Own() {}
};
template <class T> Own<T>::Own(T k) : a(k) { n = k + 1; }

// A base with no destructor and no vptr, and a member whose constructor throws: the base is not destroyed, nothing leaks.
template <class T> struct Guarded : Plain {
    L built;
    T mid;
    L later;
    Guarded(T v);
};
template <class T> Guarded<T>::Guarded(T v) : later(v), built(5) { mid = v; }

int main() {
    lfWatch();
    {
        K from(9);
        Derived<int> d(4, from);
        const Base &b = d;
        printf("%d %d %d %d %d\n", d.a.v, d.b.v, d.n, d.tag, b.kind());
        Own<int> o(6);
        printf("%d\n", o.get());
    }
    {
        Guarded<int> g(2);
        printf("%d %d %d\n", g.z, g.built.v, g.later.v);
    }
    try {
        Guarded<int> h(-1);
        printf("not reached %d\n", h.mid);
    } catch (int e) {
        printf("caught %d\n", e);
    }
    return 0;
}
