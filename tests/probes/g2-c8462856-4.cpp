#include <cstdio>
template <class R> struct Dur {
    typedef R rep;
    Dur(const R &r) : r_(r) {}
    R r_;
};
template <class D> long twice(const D &d) {
    typedef typename D::rep rep;
    typedef const rep *ptr;
    rep r = d.r_;
    ptr p = &d.r_;
    return static_cast<long>(r + *p);
}
template <class D> long cast3(const D &d) {
    typedef typename D::rep rep;
    rep r = d.r_;
    return static_cast<long>(r + (rep)3);
}
template <class D> long two(const D &d) {
    typedef typename D::rep rep;
    typedef rep again;
    again r = d.r_;
    return static_cast<long>(r + r);
}
int main() {
    Dur<int> d(21); Dur<short> e(4);
    std::printf("%ld %ld %ld %ld %ld %ld\n", twice(d), twice(e), cast3(d), cast3(e), two(d), two(e));
    return 0;
}
