#include <cstdio>
static int moves;
struct M {
    int v;
    explicit M(int x) : v(x) {}
    M(M &&o) : v(o.v) { moves++; }
    M(const M &) = delete;
};
static int take(M m) { return m.v; }
int main() {
    int r = 0;
    try { throw M(4); } catch (const M &e) { r = e.v; }
    r += take(M(5)) * 10;
    std::printf("%d\n", r);
    return 0;
}
