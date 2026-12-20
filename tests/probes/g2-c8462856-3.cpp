#include <cstdio>
template <class R> struct Dur {
    typedef R rep;
    Dur(const R &r) : r_(r) {}
    R r_;
};
template <class D> long twice(const D &d) {
    typedef typename D::rep rep;
    typedef const rep *ptr;
    typedef const rep &cref;
    typedef rep both[2];
    rep r = d.r_;
    ptr p = &d.r_;
    cref c = d.r_;
    both b = { r, c };
    return static_cast<long>(r + *p + c + b[1] + (rep)3 + (long)sizeof(rep) * 1000 + (long)sizeof(both) * 100000);
}
template <class D, class E> double mixed(const D &d, const E &e) {
    typedef typename D::rep A;
    typedef typename E::rep B;
    typedef A rep;
    A a = d.r_;
    B b = e.r_;
    { typedef B rep; rep x = b; a = (A)(a + x); }
    rep y = a;
    return (double)y / 2 + sizeof(rep);
}
int main() {
    Dur<int> d(21); Dur<short> e(4); Dur<long long> g(7); Dur<double> h(1.5); Dur<unsigned char> c(250);
    std::printf("%ld %ld %ld %ld %ld\n", twice(d), twice(e), twice(g), twice(h), twice(c));
    std::printf("%g %g %g %g\n", mixed(d, h), mixed(h, d), mixed(c, e), mixed(e, c));
    return 0;
}
