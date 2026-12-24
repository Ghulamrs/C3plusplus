// M8.6: a class template with a polymorphic base that is not its only one or not its first, made from its read: the primary
// base laid first wherever it was written, a virtual of the other one overridden, its destructor taking slots of its own.
#include "lifetime.h"

struct Plain { int p; Plain(); };
Plain::Plain() : p(3) {}
struct A { int a; A(); virtual ~A(); virtual int f() const; };
A::A() : a(1) { lfBuilt(this, "A"); }
A::~A() { lfGone(this, "A"); }
int A::f() const { return 10 + a; }
struct B { int b; B(); virtual ~B(); virtual int g(int x) const; virtual int h() const = 0; };
B::B() : b(2) { lfBuilt(this, "B"); }
B::~B() { lfGone(this, "B"); }
int B::g(int x) const { return 20 + b + x; }
struct Quiet { int q; Quiet(); virtual int f() const; };
Quiet::Quiet() : q(8) {}
int Quiet::f() const { return 80 + q; }

template <class T> struct Both : A, B {            // h through B's table by a thunk, more in A's
    T m;
    Both() : m(4) {}
    int h() const { return 30 + static_cast<int>(m); }
    virtual T more() const { return m; }
};
template <class T> struct Late : Plain, B {        // B laid first
    T m;
    explicit Late(T v) : m(v) {}
    int g(int x) const { return x + p + b + static_cast<int>(m); }
    int h() const { return p; }
};
template <class T> struct Below : Quiet, A {       // f in both tables; A's destructor in slots after Quiet's
    T m;
    Below() : m(6) {}
    ~Below() { lfGone(&m, "m"); }
    void live() { lfBuilt(&m, "m"); }
    int f() const { return 60 + static_cast<int>(m); }
};

int ofA(const A &x) { return x.f(); }
int ofB(const B &x) { return x.g(1) * 100 + x.h(); }
int ofQuiet(const Quiet &x) { return x.f(); }

int main() {
    lfWatch();
    {
        Both<int> both;
        Both<char> small;
        Late<long long> late(9);
        Below<short> below;
        below.live();
        printf("%d %d %d %d\n", ofA(both), ofB(both), both.more(), ofB(small));
        printf("%d %d\n", ofB(late), late.p);
        printf("%d %d\n", ofA(below), ofQuiet(below));
        A *p = new Both<short>;
        B *q = new Late<int>(5);
        printf("%d %d\n", ofA(*p), ofB(*q));
        delete p;
        delete q;
    }
    return 0;
}
