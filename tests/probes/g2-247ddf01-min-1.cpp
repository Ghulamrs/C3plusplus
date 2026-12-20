#include <cstdio>
#include <utility>
static int dt;
struct ItD { int *p; ~ItD() { dt++; } };
struct Tab {
    int d[4]; int n;
    Tab() : n(0) {}
    ItD insNew(int v) { d[n] = v; ItD i = { &d[n++] }; return i; }
    std::pair<ItD, bool> insert(int v) { return std::pair<ItD, bool>(insNew(v), true); }
};
int main() {
    int dv;
    { Tab td; std::pair<ItD, bool> d = td.insert(9); dv = *d.first.p; }
    std::printf("%d %d\n", dv, dt > 0);
    return 0;
}
