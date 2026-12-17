#include <algorithm>
#include <cstdio>

struct Reg {
    int n;
    bool operator<(const Reg &o) const { return n < o.n; }
};

static int span(const Reg &lo, const Reg &hi) { return hi.n - lo.n; }

int main() {
    Reg a = { 7 }, b = { 3 };
    std::printf("%d %d %d\n", std::min(a, b).n, std::max(a, b).n, span(std::min(a, b), std::max(a, b)));
    return 0;
}
