#include <cstdio>
struct V { int v; };
struct In { V v; };
struct Mid { In in; const In cin; Mid() : in(), cin() {} };
static int f(V &) { return 1; }
static int f(const V &) { return 2; }
int main() {
    Mid m; const Mid &cm = m;
    std::printf("%d %d %d %d\n", f(m.in.v), f(cm.in.v), f(m.cin.v), f(static_cast<const Mid &>(m).in.v));
    return 0;
}
