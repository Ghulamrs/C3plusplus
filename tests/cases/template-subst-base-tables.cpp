// M8.6: a class template over a base named by its parameters whose table came down from bases of its own, made from its read:
// an override of any of them, new virtuals after them, one the base's makes virtual with no keyword, a table over a plain base.
#include "lifetime.h"

struct Root { int r; Root(); virtual ~Root(); virtual int f() const; virtual int h(int x) const = 0; };
Root::Root() : r(1) { lfBuilt(this, "Root"); }
Root::~Root() { lfGone(this, "Root"); }
int Root::f() const { return 10 + r; }

template <class T> struct Mid : Root {             // one slot more than Root
    T m;
    Mid() : m(2) {}
    virtual int g(T x) const { return 20 + static_cast<int>(x + m); }
};
template <class T> struct Low : Mid<T> {           // Root's f and h, Mid's g, and slots of its own
    T l;
    Low() : l(3) {}
    int f() const { return 30 + static_cast<int>(l); }
    int h(int x) const { return x + this->r; }
    int g(T x) const { return 40 + static_cast<int>(x); }
    virtual int k(int x) const { return 50 + x; }
    virtual int k(char x) const { return 60 + x; }
    virtual int last() const = 0;
};
template <class T, class U> struct End : Low<T> {
    U u;
    End() : u(4) {}
    int k(int x) const { return 70 + x + static_cast<int>(u); }
    int last() const { return static_cast<int>(sizeof(U)); }
    int quiet() const { return this->l + this->m; }
};
template <class T> struct Plain { T p; Plain() : p(5) {} };
template <class T> struct Own : Plain<T> {         // its vptr in front of Plain<T>
    char c;
    Own() : c('o') { lfBuilt(static_cast<const Own *>(this), "Own"); }
    virtual ~Own() { lfGone(static_cast<const Own *>(this), "Own"); }
    virtual T twice() const { return this->p + this->p; }
};
template <class T> struct Over : Own<T> {
    T twice() const { return this->p * 7; }
};

int ofRoot(const Root &x) { return x.f() * 100 + x.h(2); }
int ofMid(const Mid<int> &x) { return x.g(1); }
int ofLow(const Low<int> &x) { return x.k(1) * 10000 + x.k('\1') * 100 + x.last(); }
int ofOwn(const Own<int> &x) { return x.twice(); }

int main() {
    lfWatch();
    {
        End<int, char> e;
        End<short, double> s;
        printf("%d %d %d\n", ofRoot(e), ofMid(e), ofLow(e));
        printf("%d %d %d\n", ofRoot(s), e.quiet(), s.last());
        Own<int> o;
        Over<int> v;
        printf("%d %d %c\n", ofOwn(o), ofOwn(v), v.c);
        Root *r = new End<int, int>;
        delete r;
        Own<int> *p = new Over<int>;
        delete p;
    }
    return 0;
}
