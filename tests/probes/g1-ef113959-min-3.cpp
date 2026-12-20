#include <cstdio>
#include <utility>
struct Explicit { int v; Explicit(int x) : v(x) {} explicit Explicit(Explicit &&o) : v(o.v + 100) {} Explicit(const Explicit &o) : v(o.v + 1) {} };
static int take(Explicit e) { return e.v; }
int main() {
    Explicit e(1);
    std::printf("%d\n", take(std::move(e)));
    return 0;
}
