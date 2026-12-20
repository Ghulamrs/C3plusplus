// A call through a pointer to function under a binding, its parameter a class by value that is not copied as bytes:
// a polymorphic class, and one with a copy constructor of its own - through a member pointer and through std::function.
// The argument is copied as the function's own call copies it.
#include <cstdio>
#include <functional>

struct V {
    int v;
    virtual int get() const { return v; }
};

struct C {
    int v;
    C() : v(0) {}
    C(const C &o) : v(o.v + 100) {}
};

static int viaV(V v) { return v.get(); }
static int viaC(C c) { return c.v; }

template <class T> struct Box {
    int (*f)(T);
    int run(T t) const { return f(t); }
};

int main() {
    V v;
    v.v = 9;
    C c;
    c.v = 5;
    Box<V> bv = { viaV };
    Box<C> bc = { viaC };
    std::function<int(V)> fv = viaV;
    std::printf("%d %d %d\n", bv.run(v), bc.run(c), fv(v));
    return 0;
}
