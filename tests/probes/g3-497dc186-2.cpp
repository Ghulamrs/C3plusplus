#include <cstdio>
#include <cstdint>
struct Num { double v; operator long long() const { return (long long)(v * 2); } operator double() const { return v; } operator bool() const { return v != 0; } };
template <class T> struct Conv {
    T t;
    Conv(T x) : t(x) {}
    long long wide() const { return static_cast<long long>(t) * 3; }
    unsigned narrow() const { return static_cast<unsigned char>(t) + 1u; }
    double frac() const { return static_cast<double>(t) / 4; }
    long long c1() const { return (long long)t * 3; }
    long long c2() const { return (unsigned char)(t) + 1; }
    long long c3() const { typedef long long LL; return LL(t) * 3; }
    long long c4() const { return static_cast<long long>(t + t) * 3; }
    long long c5() const { return static_cast<long long>(t * 1.5) + static_cast<long long>(-t); }
    template <class U> long long mix(U u) const { return static_cast<long long>(u) * static_cast<short>(t) + static_cast<unsigned char>(u); }
    static long long st(T x) { return static_cast<long long>(x) << 4; }
    bool truth() const { return static_cast<bool>(t); }
    long long ptr(const T *p) const { return static_cast<long long>(*p) + static_cast<long long>(p[0]); }
    long long ref(const T &r) const { return static_cast<int64_t>(r) - static_cast<int8_t>(r); }
};
int main() {
    Conv<double> d(3000000000.5); Conv<int> i(511); Conv<float> f(-7.75f); Conv<unsigned> u(4000000000u); Conv<long long> l(-(1LL << 40)); Conv<char> c('\xf0'); Conv<bool> b(true);
    Num n = { 2.75 }; Conv<Num> cn(n);
    std::printf("%lld %u %.2f %lld %lld %lld %lld %lld\n", d.wide(), d.narrow(), d.frac(), d.c1(), d.c2(), d.c3(), d.c4(), d.c5());
    std::printf("%lld %u %.2f %lld %lld %lld %lld %lld\n", i.wide(), i.narrow(), i.frac(), i.c1(), i.c2(), i.c3(), i.c4(), i.c5());
    std::printf("%lld %u %.2f %lld %lld %lld %lld\n", f.wide(), f.narrow(), f.frac(), f.c1(), f.c3(), f.c4(), f.c5());
    std::printf("%lld %u %.2f %lld %lld %lld\n", u.wide(), u.narrow(), u.frac(), u.c1(), u.c3(), u.c4());
    std::printf("%lld %u %.2f %lld %lld %lld %u %lld\n", l.wide(), l.narrow(), l.frac(), l.c4(), c.wide(), c.c2(), c.narrow(), b.wide());
    std::printf("%lld %lld %lld %lld %d %d %lld %lld %lld\n", f.mix(2.9), i.mix(-1LL), u.mix(300), Conv<double>::st(1e10), (int)f.truth(), (int)Conv<double>(0.0).truth(), d.ptr(&d.t), i.ref(i.t), l.ref(l.t));
    std::printf("%lld %.2f\n", cn.wide(), cn.frac());
    return 0;
}
