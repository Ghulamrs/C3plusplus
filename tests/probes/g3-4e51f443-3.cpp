#include <cstdio>
struct Vt { virtual int count() const { return 11; } virtual ~Vt() {} };
template <class T> struct Wrap {
    T v;
    Wrap(T x) : v(x) {}
    T get() const { return v; }
    T &ref() { return v; }
    Wrap<T> twice() const { return Wrap<T>(v + v); }
    operator T() const { return v; }
};
template <class T> Wrap<T> wrap(T x) { return Wrap<T>(x); }
template <class T> Wrap<T> wrap2(T x, T y) { return Wrap<T>(x + y); }
template <class T> const Wrap<T> cwrap(const T &x) { return Wrap<T>(x); }
template <class T> struct User {
    T base;
    User(T b) : base(b) {}
    template <class U> T a(U u) { return wrap(u).get() + base; }
    template <class U> T b(U u, U w) { return wrap2(u, w).twice().get() + wrap(base).get(); }
    template <class U> T c(const U &u) { return cwrap(u).get(); }
    template <class U> T d(U u) { T t = wrap(u); return t + wrap<T>(u).twice().twice().get(); }
    template <class U> void e(U u) { wrap(u).ref() += 1; base += wrap(u).ref(); }
    template <class U> bool f(U u, U w) { return wrap(u).get() < wrap(w).get(); }
};
int main() {
    User<int> i(100); User<double> d(0.5); User<long long> l(1LL << 40); User<char> c('a');
    int r0 = i.a(5), r1 = i.b(2, 3), r2 = i.c(7), r3 = i.d((short)4);
    i.e(9);
    double r4 = d.a(1.25f), r5 = d.b(1, 2), r6 = d.d(3);
    long long r7 = l.a(1), r8 = l.b(5LL, 6LL);
    char r9 = c.a((char)1);
    std::printf("%d %d %d %d %d %g %g %g %lld %lld %c %d %d\n", r0, r1, r2, r3, i.base, r4, r5, r6, r7, r8, r9, (int)i.f(1, 2), (int)d.f(2.5, 1.5));
    return 0;
}
