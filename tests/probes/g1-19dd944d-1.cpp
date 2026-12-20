#include <cstdio>
#include <vector>
namespace opt {
struct Effects { unsigned reads = 0; unsigned writes = 0; };
template <class E> struct FlowOf {
    std::vector<Effects> effects;
    std::vector<int> ints;
    std::vector<long long> wides;
    std::vector<double> dbls;
    template <class Fn> long long a(const std::vector<E> &s, Fn f) {
        ints.assign(s.size(), 0);
        ints.assign(s.size(), f(4));
        long long t = static_cast<long long>(ints.size()) * 100 + ints[1];
        ints.assign(5u, 3);
        return t * 1000 + static_cast<long long>(ints.size()) * 10 + ints[4];
    }
    template <class Fn> long long b(const std::vector<E> &s, Fn f) {
        wides.assign(2, 7);
        dbls.assign(3, 4);
        ints.assign(4, 9);
        return static_cast<long long>(wides.size()) * 1000 + wides[1] * 100 + static_cast<long long>(dbls.size() * 10 + dbls[2]) + ints.size() * 10000 + ints[3] * 100000 + f(0);
    }
    template <class Fn> long long c(const std::vector<E> &s, Fn f) {
        const int raw[] = { 4, 5, 6 };
        ints.assign(raw, raw + 3);
        wides.assign(ints.begin(), ints.end());
        dbls.assign(s.size(), 2);
        return static_cast<long long>(ints.size()) * 1000 + ints[0] * 100 + wides[2] * 10 + static_cast<long long>(dbls.size()) * 10000 + static_cast<long long>(dbls[2]) + f(0);
    }
    template <class Fn> long long d(const std::vector<E> &s, Fn f) {
        effects.assign(s.size(), Effects());
        effects.assign(2, Effects());
        Effects one; one.reads = 6;
        effects.assign(s.size() + 1, one);
        effects.resize(s.size() + 2, one);
        return static_cast<long long>(effects.size()) * 10 + effects[3].reads + f(0);
    }
};
struct Entry { int v; };
}
struct One { int operator()(int x) const { return x + 1; } };
int main() {
    std::vector<opt::Entry> v(3);
    opt::FlowOf<opt::Entry> fl;
    std::printf("%lld %lld %lld %lld\n", fl.a(v, One()), fl.b(v, One()), fl.c(v, One()), fl.d(v, One()));
    return 0;
}
