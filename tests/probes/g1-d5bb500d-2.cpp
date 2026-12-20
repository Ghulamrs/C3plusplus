#include <cstdio>
#include <string>
#include <vector>
struct Outer {
    int base;
    struct Inner {
        int k;
        template <class T> T scaled(T x) const { return static_cast<T>(x * k); }
    };
    Inner in;
    template <class T> Outer(T x, int k) : base(static_cast<int>(x)) { in.k = k; }
    template <class T> int operator()(T x) const { return base + static_cast<int>(x); }
    template <class T> Outer &operator=(const std::vector<T> &v) { base = static_cast<int>(v.size()); return *this; }
    template <class T> bool operator==(const T &o) const { return base == static_cast<int>(o); }
    template <class It> int sum(It b, It e) const { int s = base; for (; b != e; ++b) s += static_cast<int>(*b); return s; }
    template <class F> int apply(F f) const { return f(base); }
    template <class C> int size(const C &c) const { return static_cast<int>(c.size()) + base; }
    virtual int virt(int x) const { return apply([x](int b) { return b * x; }); }
    virtual ~Outer() {}
};
struct Derived : Outer {
    Derived() : Outer(2.9, 3) {}
    int virt(int x) const { return this->template sum<const int *>(&x, &x + 1) + size(std::string("abc")); }
    template <class T> int own(T x) const { return (*this)(x) + in.scaled(x); }
};
int main() {
    Outer o(7L, 2);
    Derived d;
    const Outer &r = d;
    std::vector<char> vc(4);
    const double dd[] = { 1.5, 2.5 };
    double asD = o.base + 0.5; int asI = o.base; long long asL = d.base;
    std::printf("%.1f %d %lld %d %d %d %.1f\n", asD, asI, asL, o(3), o('a'), o.in.scaled(5), o.in.scaled(1.5));
    std::printf("%d %d %d %d %d %d\n", o == 7, o == 7.5, o.sum(dd, dd + 2), o.size(vc), o.virt(3), r.virt(4));
    o = vc;
    std::printf("%d %d %d\n", o.base, d.own(2), d.own(1.5));
    return 0;
}
