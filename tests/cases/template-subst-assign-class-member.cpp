// cx-m87al: `a = e.m` and `a = p->m`, a bound class's object given a class-typed data member of another class's object - the
// member an lvalue reached, copied by the class's copy assignment or as its bytes; under the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct K {
    int n;
    K();
    K(const K &o);
    ~K();
    K &operator=(const K &o);
};
K::K() : n(0) { lfBuilt(this, "K"); }
K::K(const K &o) : n(o.n) { lfBuilt(this, "K"); }
K::~K() { lfGone(this, "K"); }
K &K::operator=(const K &o) { n = o.n + 100; return *this; }

struct Raw { int a, b; };

template <class A, class B> struct Two { A first; B second; };

template <class A, class B> struct Shelf {
    B last;
    int used;
    Shelf();
    int put(const Two<A, B> &e);
    void take(Two<A, B> *e);
};
template <class A, class B> Shelf<A, B>::Shelf() : used(0) {}
template <class A, class B> int Shelf<A, B>::put(const Two<A, B> &e) { last = e.second; return ++used; }
template <class A, class B> void Shelf<A, B>::take(Two<A, B> *e) { last = e->second; used += 10; }

int main() {
    lfWatch();
    {
        Two<int, K> e;
        e.first = 1;
        e.second.n = 5;
        Shelf<int, K> s;
        const int u = s.put(e);
        printf("%d %d\n", u, s.last.n);
        e.second.n = 7;
        s.take(&e);
        printf("%d %d\n", s.used, s.last.n);
    }
    Two<char, Raw> r = { 'x', { 3, 4 } };
    Shelf<char, Raw> w;
    w.put(r);
    printf("%d %d\n", w.last.a, w.last.b);
    r.second.b = 9;
    w.take(&r);
    printf("%d %d %d\n", w.used, w.last.a, w.last.b);
    return 0;
}
