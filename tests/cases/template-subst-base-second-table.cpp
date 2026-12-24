// M8.6: a class template over bases named by its parameters, more than one of them polymorphic or the first plain, made from
// its read: which base is primary, and which function is virtual, are the binding's to say.
#include "lifetime.h"

struct A { int a; A(); virtual ~A(); virtual int f() const; };
A::A() : a(1) { lfBuilt(this, "A"); }
A::~A() { lfGone(this, "A"); }
int A::f() const { return 10 + a; }
template <class T> struct B {
    T b;
    B() : b(2) {}
    virtual int g() const { return 20 + static_cast<int>(b); }
};
template <class T> struct Two : A, B<T> { T t; Two() : t(3) {} };
template <class T> struct Quiet { T q; Quiet() : q(4) {} };
template <class T> struct Low : Two<T> {           // g is B<T>'s, off the primary chain
    int g() const { return 30 + static_cast<int>(this->t); }
};
template <class T> struct Swap : Quiet<T>, B<T> {  // B<T> laid first
    T s;
    Swap() : s(5) {}
    int g() const { return 40 + static_cast<int>(this->q); }
};
struct Seed : B<char>, Quiet<short> {};       // both complete where Pair is read
template <class T> struct Pair : B<T>, B<char>, Quiet<short> {
    int g() const { return 50 + static_cast<int>(sizeof(T)); }
    virtual int own() const { return this->q; }
};

int ofA(const A &x) { return x.f(); }
int ofB(const B<int> &x) { return x.g(); }
int ofP(const B<char> &x) { return x.g(); }

int main() {
    lfWatch();
    {
        Two<int> two;
        Low<int> low;
        Swap<int> swap;
        Pair<int> pair;
        printf("%d %d %d %d\n", ofA(two), ofB(two), ofA(low), ofB(low));
        printf("%d %d %d %d\n", ofB(swap), swap.q, swap.b, swap.s);
        printf("%d %d %d\n", ofB(pair), ofP(pair), pair.own());
        A *p = new Low<int>;
        delete p;
    }
    return 0;
}
