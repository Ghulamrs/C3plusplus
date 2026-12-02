// R5-m step 8: a class template's constructor with an empty mem-initialiser list over a base that has a destructor, and a
// member whose default constructor throws - the base is destroyed on the way out ([except.ctor]/3), with every member built
// before it. The base is a plain class, a dependent class template, or both; one body throws after its members are built.
#include "lifetime.h"

static int armed = 0;

struct Thrower {
    int k;
    Thrower();
};
Thrower::Thrower() : k(armed) { if (armed != 0) throw armed; printf("Thrower()\n"); }

struct L {
    int v;
    L();
    ~L();
};
L::L() : v(4) { lfBuilt(this, "L"); printf("L()\n"); }
L::~L() { lfGone(this, "L"); printf("~L %d\n", v); }

struct Dtor {
    int w;
    Dtor();
    ~Dtor();
};
Dtor::Dtor() : w(8) { lfBuilt(this, "Dtor"); printf("Dtor()\n"); }
Dtor::~Dtor() { lfGone(this, "Dtor"); printf("~Dtor %d\n", w); }

// Written while a string literal beside a dependent argument in a template's body was refused (mended with
// tests/cases/template-printf-in-based-ctor): the bodies say what they do through these.
static void dbBuilt(const void *p) { lfBuilt(p, "DB"); printf("DB()\n"); }
static void dbGone(const void *p, int v) { lfGone(p, "DB"); printf("~DB %d\n", v); }
static void said(int which) { printf("E%d()\n", which); }

template <class T> struct DB {
    T v;
    DB() : v(T(5)) { dbBuilt(this); }
    ~DB() { dbGone(this, (int)v); }
};

// A plain base, the throwing member first.
template <class T> struct E1 : Dtor {
    Thrower th;
    T t;
    E1() { t = 1; said(1); }
};

// A dependent base, a member with a destructor built before the one that throws.
template <class T> struct E2 : DB<T> {
    L keep;
    Thrower th;
    E2() { said(2); }
};

// Two bases with destructors, the dependent one second; the constructor defined outside its class.
template <class T> struct E3 : Dtor, DB<T> {
    L keep;
    Thrower th;
    E3();
};
template <class T> E3<T>::E3() { said(3); }

// Nothing throws while building: the body does, after its members are built.
template <class T> struct E4 : DB<T> {
    L keep;
    E4() { if (armed != 0) throw armed + 10; said(4); }
};

// A dependent base and no member with a destructor: the read knows of no pad; the body's call throws.
static int poke() { if (armed != 0) throw armed + 20; return 6; }
template <class T> struct E5 : DB<T> {
    int x;
    E5() { x = poke(); said(5); }
};

int main() {
    lfWatch();
    {
        E1<int> a;
        E2<int> b;
        E3<int> c;
        E4<int> d;
        E5<int> e;
        printf("%d %d %d %d %d\n", a.w + a.t, b.keep.v, c.w + c.v, d.v, e.x);
    }
    armed = 1;
    try { E1<int> a; printf("not reached %d\n", a.t); } catch (int e) { printf("caught %d\n", e); }
    armed = 2;
    try { E2<int> b; printf("not reached %d\n", b.keep.v); } catch (int e) { printf("caught %d\n", e); }
    armed = 3;
    try { E3<int> c; printf("not reached %d\n", c.w); } catch (int e) { printf("caught %d\n", e); }
    armed = 4;
    try { E4<int> d; printf("not reached %d\n", d.v); } catch (int e) { printf("caught %d\n", e); }
    armed = 5;
    try { E5<int> e; printf("not reached %d\n", e.x); } catch (int e) { printf("caught %d\n", e); }
    return 0;
}
