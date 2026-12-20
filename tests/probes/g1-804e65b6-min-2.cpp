#include <cstdio>
int made = 0, gone = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
template <class F, class R, class... Args> struct Model {
    static int field(void *p, Args... a) { return (*static_cast<F *>(p))(a...).v; }
    static void drop(void *p, Args... a) { (*static_cast<F *>(p))(a...); }
};
struct MakeTr { int base; Tr operator()(int x) const { return Tr(base + x); } };
int main() {
    MakeTr m = { 10 };
    int f = Model<MakeTr, Tr, int>::field(&m, 3);
    Model<MakeTr, Tr, int>::drop(&m, 4);
    std::printf("%d live=%d\n", f, made - gone);
    return 0;
}
