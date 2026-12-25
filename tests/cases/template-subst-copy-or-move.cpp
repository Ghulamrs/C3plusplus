// cx-m87z: an object of a bound class copied from one of its class - returned, passed by value, assigned - by the constructor
// [class.copy] names: `N(N &)` from a non-const lvalue, the copy again for a parameter where no move is, a prvalue's move.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct N { int v; N(); N(N &o); ~N(); };
N::N() : v(1) { lfBuilt(this, "N"); }
N::N(N &o) : v(o.v + 10) { lfBuilt(this, "N"); }
N::~N() { lfGone(this, "N"); }

struct M { int v; M(); M(const M &o); M(M &&o); M &operator=(const M &o); ~M(); };
M::M() : v(0) { lfBuilt(this, "M"); }
M::M(const M &o) : v(o.v + 10) { lfBuilt(this, "M"); }
M::M(M &&o) : v(o.v + 100) { lfBuilt(this, "M"); }
M &M::operator=(const M &o) { v = o.v + 1000; return *this; }
M::~M() { lfGone(this, "M"); }

template <class T> T deref(T *p) { return *p; }
template <class T> T same(T x) { return x; }
template <class T> struct Box { int take(T t) { return t.v % 100; } };     // the prvalue's move may be elided: not printed
template <class T> int given(Box<T> &b) { return b.take(T()); }
template <class T> struct H { T m; };
template <class T> void put(H<T> &a, const H<T> &b) { a.m = b.m; }
template <class T> int thrown(T *p) {
    T a(*p);
    if (a.v > 0) throw 7;
    T b(*p);
    return b.v;
}
template <class T> int thrownValue(T *p) {
    T a(*p);
    if (a.v > 0) throw a.v;
    T b(*p);
    return b.v;
}

int main() {
    lfWatch();
    {
        N n;
        M m;
        m.v = 2;
        printf("%d %d\n", deref(&n).v, deref(&m).v);
        printf("%d %d\n", same(n).v, same(m).v);
        Box<M> b;
        printf("%d\n", given(b));
        H<M> x, y;
        y.m.v = 5;
        put(x, y);
        printf("%d\n", x.m.v);
        try {
            printf("%d\n", thrown(&m));
        } catch (int e) {
            printf("caught %d\n", e);
        }
        try {
            printf("%d\n", thrownValue(&m));
        } catch (int e) {
            printf("caught %d\n", e);
        }
    }
    return 0;
}
