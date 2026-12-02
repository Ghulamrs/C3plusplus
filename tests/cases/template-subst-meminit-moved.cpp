// R5-m: a class template's constructor whose mem-initialiser builds a class member from an xvalue of its own class,
// `: second(static_cast<T2 &&>(b))` as std::pair's - by the member class's move constructor where it has one, else by its
// copy constructor - made under the class's binding; the first member from a const reference by its copy constructor.
#include "lifetime.h"

struct M {
    int v;
    M(int x);
    M(const M &o);
    M(M &&o);
    ~M();
};
M::M(int x) : v(x) { lfBuilt(this, "M"); printf("M(%d)\n", v); }
M::M(const M &o) : v(o.v + 100) { lfBuilt(this, "M"); printf("M copy %d\n", v); }
M::M(M &&o) : v(o.v + 1000) { o.v = -1; lfBuilt(this, "M"); printf("M move %d\n", v); }
M::~M() { lfGone(this, "M"); printf("~M %d\n", v); }

struct C {
    int v;
    C(int x);
    C(const C &o);
};
C::C(int x) : v(x) { printf("C(%d)\n", v); }
C::C(const C &o) : v(o.v + 100) { printf("C copy %d\n", v); }

template <class T1, class T2> struct Two {
    T1 first;
    T2 second;
    Two(const T1 &a, T2 &&b) : first(a), second(static_cast<T2 &&>(b)) {}
};

int main() {
    lfWatch();
    {
        M a(1), b(2);
        Two<M, M> t(a, static_cast<M &&>(b));
        printf("%d %d %d %d\n", t.first.v, t.second.v, a.v, b.v);
        C c(3), d(4);
        Two<C, C> u(c, static_cast<C &&>(d));
        printf("%d %d\n", u.first.v, u.second.v);
        Two<int, M> w(5, M(6));
        printf("%d %d\n", w.first, w.second.v);
    }
    return 0;
}
