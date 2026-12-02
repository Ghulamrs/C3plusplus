// R5-m step 8: a class template with a base and a virtual function whose constructor's mem-initialisers build class members -
// the base built first by its default constructor, then the vptr stored, then the members in declaration order; a later
// member's constructor throws, and the base and the members built before it are destroyed. Every constructor is in its class,
// a body read at its declaration. Owned's base has a destructor; Node is <__tree>'s node; Empty's list is empty.
#include "lifetime.h"
#include <utility>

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
    Derived(T k, const K &from) : b(from), a(k, 1) { n = k; }     // in the class: a body read at its declaration
    int kind() const { return 2 + a.v + b.v + n; }
};

// A vptr of its own and no base.
template <class T> struct Own {
    K a;
    T n;
    Own(T k) : a(k) { n = k + 1; }
    virtual int get() const { return a.v + n; }
    virtual ~Own() {}
};

// A base with no destructor and no vptr, and a member whose constructor throws: the base is not destroyed, nothing leaks.
template <class T> struct Guarded : Plain {
    L built;
    T mid;
    L later;
    Guarded(T v) : later(v), built(5) { mid = v; }
};

// A base with a destructor guards the members built after it: a later member throws, the base is destroyed.
struct Dtor {
    int w;
    Dtor();
    ~Dtor();
};
Dtor::Dtor() : w(8) { lfBuilt(this, "Dtor"); printf("Dtor()\n"); }
Dtor::~Dtor() { lfGone(this, "Dtor"); printf("~Dtor %d\n", w); }

template <class T> struct Owned : Dtor {
    L first;
    T t;
    L second;
    Owned(T v) : second(v), first(1) { t = v; }
};

// A tree node's shape: a base with a constructor and no destructor, a value with one copied or moved in.
struct Val {
    int x;
    Val(int v);
    Val(const Val &o);
    Val(Val &&o);
    ~Val();
};
Val::Val(int v) : x(v) { lfBuilt(this, "Val"); printf("Val(%d)\n", x); }
Val::Val(const Val &o) : x(o.x + 10) { lfBuilt(this, "Val"); printf("Val copy %d\n", x); }
Val::Val(Val &&o) : x(o.x + 20) { lfBuilt(this, "Val"); printf("Val move %d\n", x); }
Val::~Val() { lfGone(this, "Val"); printf("~Val %d\n", x); }

struct Link {
    Link *next;
    int height;
    Link() : next(0), height(0) {}
};
template <class V> struct Node : Link {
    V value;
    explicit Node(const V &v) : value(v) { height = 1; }
    explicit Node(V &&v) : value(std::move(v)) { height = 2; }
};

// An empty mem-initialiser list in a class with a base that has a destructor.
template <class T> struct Empty : Dtor {
    Plain p;
    T t;
    Empty() { t = w + p.z; }
};

int main() {
    lfWatch();
    {
        Owned<int> ok(4);
        printf("%d %d %d %d\n", ok.w, ok.first.v, ok.t, ok.second.v);
    }
    try {
        Owned<int> bad(-2);
        printf("not reached %d\n", bad.t);
    } catch (int e) {
        printf("caught %d\n", e);
    }
    {
        Val a(1);
        Node<Val> n1(a);
        Node<Val> n2(Val(2));
        printf("%d %d %d %d\n", n1.value.x, n1.height, n2.value.x, n2.height);
        Empty<int> e;
        printf("%d %d\n", e.t, e.w);
    }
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
