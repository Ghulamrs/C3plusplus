#include <cstdio>
#include <algorithm>
struct ByAbs { bool operator()(int a, int b) const { return (a < 0 ? -a : a) < (b < 0 ? -b : b); } };
int main() {
    int a = -5, b = 3;
    std::printf("%d %d\n", std::min(a, b, ByAbs()), std::max(a, b, ByAbs()));
    return 0;
}
