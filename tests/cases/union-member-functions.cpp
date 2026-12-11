// [class.union]/1: a union may have member functions, constructors and a destructor, but no virtual one; each
// constructor initialises at most one member, out of line, static, as an operator, in a template or constexpr.
#include <cstdio>

union U {
    int i;
    float f;
    U() : i(7) {}
    explicit U(float x) : f(x) {}
    int get() const { return i; }
    void set(int v) { i = v; }
    static int twice(int v) { return v * 2; }
    U &operator=(int v) { i = v; return *this; }
    bool operator==(const U &o) const { return i == o.i; }
};

union V { long l; char c[8]; V(long x) : l(x) {} ~V() { std::printf("~V %ld\n", l); } };

union N { int i = 5; float f; int get() const; };
int N::get() const { return i; }

template <class T> union Box {
    T v;
    unsigned char raw[sizeof(T)];
    Box(T x) : v(x) {}
    T value() const { return v; }
    int first() const { return raw[0]; }
};

union C { int i; constexpr C(int x) : i(x) {} constexpr int get() const { return i; } };
constexpr C k(4);

int main() {
    U u;
    std::printf("%d\n", u.get());
    u.set(5);
    std::printf("%d %d\n", u.i, U::twice(u.get()));
    U w(1.5f);
    std::printf("%g\n", w.f);
    u = 9;
    U x;
    x = 9;
    std::printf("%d %d\n", u.get(), u == x ? 1 : 0);
    { V v(42); std::printf("%d\n", v.c[0]); }
    U arr[2];
    std::printf("%d\n", arr[1].i);
    U *p = new U;
    p->set(11);
    std::printf("%d\n", p->get());
    delete p;
    N n;
    N m = n;
    m.i = 8;
    std::printf("%d %d\n", n.get(), m.get());
    Box<int> b(0x105);
    std::printf("%d %d\n", b.value(), b.first());
    Box<double> d(2.5);
    Box<double> e = d;
    std::printf("%g\n", e.value());
    static_assert(k.get() == 4, "a constexpr union");
    int sized[k.get()];
    std::printf("%d\n", static_cast<int>(sizeof sized / sizeof sized[0]));
    return 0;
}
