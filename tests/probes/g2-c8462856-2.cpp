#include <cstdio>
static int ctor, copies, dtors;
struct Obj { int v; Obj(int x = 3) : v(x) { ctor++; } Obj(const Obj &o) : v(o.v) { copies++; } ~Obj() { dtors++; } };
template <class T> struct Traits { typedef T type; typedef T *pointer; typedef const T &cref; enum { size = sizeof(T) }; };
struct Outer {
    template <class T> int member(const T &t) const {
        typedef typename Traits<T>::type type;
        typedef typename Traits<T>::cref cref;
        typedef Traits<T> traits;
        type copy = t;
        cref r = copy;
        typedef typename traits::pointer pointer;
        pointer p = &copy;
        return r.v + p->v + (int)traits::size;
    }
};
template <class T> int func(const T &t) {
    typedef T self;
    typedef self again;
    typedef again *ptr;
    typedef int (self::*mem);
    typedef struct { int a; int b; } local;
    again x(t);
    ptr p = &x;
    mem m = &self::v;
    local l = { t.v, 5 };
    return (p->*m) + l.a + l.b;
}
template <class T> struct Cls {
    T held;
    int go() const { typedef T mine; typedef const mine &cr; cr r = held; mine m = r; return m.v * 2; }
};
int main() {
    Obj o(10);
    Outer out;
    int a = out.member(o);
    int b = func(o);
    Cls<Obj> c; c.held.v = 6;
    int d = c.go();
    std::printf("%d %d %d n%d c%d d%d\n", a, b, d, ctor, copies, dtors);
    return 0;
}
