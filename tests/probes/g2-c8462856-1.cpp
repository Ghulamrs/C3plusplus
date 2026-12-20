#include <cstdio>
#include <vector>
template <class R> struct Dur {
    typedef R rep;
    typedef const R *ptr;
    typedef R arr[3];
    typedef R (*fn)(R);
    struct Inner { R x; };
    Dur(const R &r) : r_(r) {}
    R r_;
};
template <class T> T dbl(T x) { return x + x; }
template <class D> long long many(const D &d) {
    typedef typename D::rep rep;
    typedef typename D::ptr ptr;
    typedef typename D::arr arr;
    typedef typename D::fn fn;
    typedef typename D::Inner Inner;
    typedef rep &ref;
    typedef std::vector<rep> vec;
    typedef unsigned long long ull;
    rep r = d.r_;
    ptr p = &d.r_;
    arr a = { r, r, r };
    fn f = 0; (void)f;
    Inner in; in.x = dbl(r);
    ref rr = r;
    rr += 1;
    vec v(2, r);
    typedef typename vec::size_type size_type;
    size_type n = v.size();
    ull big = (ull)sizeof(rep) * 1000000;
    return (long long)(*p + a[2] + in.x + r + v[1]) + (long long)n * 100 + (long long)big;
}
template <class D> int shadow(const D &d) {
    typedef int rep;
    rep x = 1;
    { typedef typename D::rep rep; rep y = d.r_; x += sizeof(y); }
    { typedef char rep; rep z = 'a'; x += sizeof(z) * 100; }
    return x;
}
int main() {
    Dur<int> d(21); Dur<short> e(4); Dur<long long> g(1LL << 33); Dur<double> h(1.5); Dur<char> c('a');
    std::printf("%lld %lld %lld %lld %lld\n", many(d), many(e), many(g), many(h), many(c));
    std::printf("%d %d %d\n", shadow(d), shadow(g), shadow(c));
    return 0;
}
