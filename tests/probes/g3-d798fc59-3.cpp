#include <cstdio>
namespace ns { template <class I> struct wrap { I i; wrap(I x) : i(x) {} }; }
int ctor = 0, cpy = 0, mov = 0, dtor = 0;
struct P {
    int v;
    P(int x) : v(x) { ctor++; }
    P(const P &o) : v(o.v) { cpy++; }
    P(P &&o) : v(o.v) { o.v = -1; mov++; }
    ~P() { dtor++; }
};
template <class T> struct Holder {
    typedef ns::wrap<T> wrap;
    typedef T value;
    T make(int k) { return T(k); }
    int f(int k) { return wrap(make(k)).i.v; }
    int g(int k) { T t(k); return wrap(t).i.v + value(k + 1).v; }
};
struct Q { int v; Q(int x) : v(x * 2) {} };
int main() {
    Holder<P> h;
    Holder<Q> q;
    int a = h.f(3), b = h.g(10), c = q.f(4), d = q.g(5);
    std::printf("%d %d %d %d\n", a, b, c, d);
    std::printf("%d %d %d\n", ctor, cpy + mov, dtor);
    return 0;
}
