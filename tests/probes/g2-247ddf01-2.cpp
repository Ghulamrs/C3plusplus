#include <cstdio>
#include <utility>
static int dt;
struct It { int *p; };
struct ItC { int *p; ItC(int *q) : p(q) {} };
struct ItD { int *p; ~ItD() { dt++; } };
struct Wide { long a, b, c; };
template <class T, class I> struct Tab {
    T d[4]; int n;
    Tab() : n(0) {}
    I insNew(const T &v) { d[n] = v; I i = { &d[n++] }; return i; }
    Wide wide(long x) const { Wide w = { x, x + 1, x + 2 }; return w; }
    std::pair<I, bool> insert(const T &v) { return std::pair<I, bool>(insNew(v), true); }
    std::pair<Wide, long> w1(long x) const { return std::pair<Wide, long>(wide(x), x); }
    std::pair<long, Wide> w2(long x) const { std::pair<long, Wide> r(x, wide(x)); return r; }
    std::pair<Wide, Wide> w3(long x) const { return std::pair<Wide, Wide>(wide(x), wide(x * 2)); }
};
template <class T> struct TabC {
    T d[4]; int n;
    TabC() : n(0) {}
    ItC insNew(const T &v) { d[n] = v; return ItC(&d[n++]); }
    std::pair<ItC, bool> insert(const T &v) { return std::pair<ItC, bool>(insNew(v), true); }
};
int main() {
    Tab<int, It> t;
    std::pair<It, bool> a = t.insert(5);
    std::pair<Wide, long> w1 = t.w1(10);
    std::pair<long, Wide> w2 = t.w2(20);
    std::pair<Wide, Wide> w3 = t.w3(30);
    TabC<int> tc;
    std::pair<ItC, bool> c = tc.insert(8);
    int dv;
    dv = 9; dt = 1;
    std::printf("%d %d %ld %ld %ld %ld %ld %d %d %d dt%d\n", *a.first.p, a.second, w1.first.c, w1.second, w2.second.b, w3.first.a, w3.second.c, *c.first.p, c.second, dv, dt > 0);
    return 0;
}
