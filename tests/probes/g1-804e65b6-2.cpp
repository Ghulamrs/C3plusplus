#include <cstdio>
#include <string>
#include <vector>
int made = 0, gone = 0, calls = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
struct Pair { int a; int b; };
struct Wide { long long a, b, c; };
template <class F, class R, class... Args> struct Model {
    static R call(void *p, Args... a) { return (*static_cast<F *>(p))(a...); }
    static int field(void *p, Args... a) { return (*static_cast<F *>(p))(a...).v; }
    static void drop(void *p, Args... a) { (*static_cast<F *>(p))(a...); }
    static R twice(void *p, Args... a) { (*static_cast<F *>(p))(a...); R r = (*static_cast<F *>(p))(a...); return r; }
};
struct MakeTr { int base; Tr operator()(int x) const { if (++calls == 6) throw 6; return Tr(base + x); } };
struct MakeWide { Wide operator()(int x, long long y) const { Wide w = { x, y, x + y }; return w; } };
struct MakeVec { std::vector<int> operator()(int n) const { return std::vector<int>(n, 3); } };
struct MakeStr { std::string operator()(const std::string &s, char c) const { return s + c; } };
struct MakePair { Pair operator()() const { Pair p = { 8, 9 }; return p; } };
int main() {
    {
        MakeTr m = { 10 }; MakeWide mw; MakeVec mv; MakeStr ms; MakePair mp;
        Tr a = Model<MakeTr, Tr, int>::call(&m, 2);
        int f = Model<MakeTr, Tr, int>::field(&m, 3);
        Model<MakeTr, Tr, int>::drop(&m, 4);
        Tr t = Model<MakeTr, Tr, int>::twice(&m, 5);
        std::printf("%d %d %d live=%d\n", a.v, f, t.v, made - gone);
        try { Model<MakeTr, Tr, int>::twice(&m, 5); } catch (int x) { std::printf("caught %d live=%d\n", x, made - gone); }
        Wide w = Model<MakeWide, Wide, int, long long>::call(&mw, 1, 1LL << 40);
        std::vector<int> v = Model<MakeVec, std::vector<int>, int>::twice(&mv, 4);
        std::string s = Model<MakeStr, std::string, const std::string &, char>::call(&ms, "ab", 'c');
        Pair p = Model<MakePair, Pair>::call(&mp);
        std::printf("%lld %d %s %d\n", w.c, static_cast<int>(v.size()), s.c_str(), p.a + p.b);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
