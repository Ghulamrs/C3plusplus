#include <cstdio>
#include <functional>
#include <string>
#include <vector>
int made = 0, gone = 0;
struct Id { int v; int w; };
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
struct Big { double d[5]; long long tag; };
static Id plainId(int i) { Id r = { i, i * 2 }; return r; }
static Tr plainTr(int i) { return Tr(i + 1); }
struct Functor { int base; Big operator()(int i, double x) const { Big b = { { x, 2, 3, 4, 5 }, i + base }; return b; } };
int main() {
    {
        int base = 3;
        std::function<Id(int)> a = plainId;
        std::function<Tr(int)> b = plainTr;
        std::function<Tr(int)> c = [base](int i) { return Tr(i * base); };
        std::function<Big(int, double)> d = Functor{base};
        std::function<std::vector<int>(int)> e = [](int n) { return std::vector<int>(n, 7); };
        std::function<std::string(const std::string &, int)> f = [](const std::string &s, int n) { return s + std::string(n, '!'); };
        std::function<Tr()> g = [] { return Tr(11); };
        const Id id = a(4);
        const Tr t1 = b(5);
        Tr t2 = c(6);
        t2 = c(7);
        b(8);
        const Tr &ref = g();
        std::printf("%d %d %d %d %d live=%d\n", id.v, id.w, t1.v, t2.v, ref.v, made - gone);
        const Big big = d(2, 1.5);
        const int sum = c(9).v + g().v;
        std::printf("%lld %.1f %d %s %d\n", big.tag, big.d[0], static_cast<int>(e(4).size()), f("ab", 2).c_str(), sum);
        std::printf("live=%d\n", made - gone);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
