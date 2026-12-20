#include <cstdio>
struct Hv { int v; explicit Hv(int x) : v(x) {} Hv(const Hv &o) : v(o.v) {} ~Hv() {} };
template <class T> Hv operator-(const T &a, const Hv &b) { return Hv(a.v - b.v); }
int main() {
    Hv a(9), b(4);
    std::printf("%d\n", (a - b).v);
    return 0;
}
