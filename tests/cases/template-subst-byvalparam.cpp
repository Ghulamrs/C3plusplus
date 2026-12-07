// R5-e step 2 (m8r5e4): a by-value parameter of a class the read named over the parameters, the
// class without a destructor - its members read, a local built from it, passed on by value; and
// one whose body names a static through the parameter's type (`T::s`), which falls back by name.
#include <cstdio>
struct P {
    int a, b;
    static int s;
};
int P::s = 7;
struct Q {
    double x;
    int n;
};
template <class T> int sum(T v) { return v.a + v.b; }
template <class T> int twice(T v) { T w(v); return sum(w) * 2; }
template <class T> double scale(T q, int k) { q.n += k; return q.x * q.n; }
template <class T> int withStatic(T v, int k) { return v.a + k + T::s; }
int main() {
    P p = {3, 4};
    Q q = {1.5, 2};
    std::printf("%d %d %g %d\n", sum(p), twice(p), scale(q, 2), withStatic(p, 1));
    std::printf("%d %g\n", p.a + p.b, q.x * q.n);
    return 0;
}
