#include <cstdio>
struct V { int v; V(int x = 0) : v(x) {} V(const V &o) : v(o.v + 100) {} V(V &&o) : v(o.v + 1000) {} };
int take(V v) { return v.v; }
int main() {
    const V held(5);
    int base = 3;
    std::printf("%d\n", take(base > 100 ? V(1) : held) % 1000);
    return 0;
}
