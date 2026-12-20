#include <cstdio>
struct B { int v; B(int x) : v(x) {} virtual ~B() {} virtual int get() const { return v; } };
struct D : B { int w; D(int x, int y) : B(x), w(y) {} int get() const { return v * w; } };
struct C { int v; operator int() const { return v; } };
template <class T> struct Wrap {
    template <class U> static int value(const U &u) { return T(u).get(); }
    template <class U, class V> static int pair(const U &u, const V &v) { return T(u, v).get() + T(v, u).w; }
};
template <class T, class U> int through(U u) { return int(T(u)) + int(T(u + 1)); }
int main() {
    C c = {4};
    printf("%d %d %d %d\n", Wrap<B>::value(3), Wrap<B>::value(c), Wrap<D>::pair(2, c), Wrap<D>::pair((short)5, 6LL));
    printf("%d %d\n", through<long long, int>(7), through<double, float>(1.5f));
    return 0;
}
