#include <cstdio>
template <int N, int D> struct Ratio { static const long long num = N; static const long long den = D; };
template <class R, class P> struct Dur {
    typedef P period;
    R r;
    explicit Dur(const R &x) : r(x) {}
};
template <class To> long long den() { return To::period::den; }
int main() {
    std::printf("%lld\n", den<Dur<double, Ratio<1, 1000> > >());
    return 0;
}
