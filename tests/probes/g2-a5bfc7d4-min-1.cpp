#include <cstdio>
#include <utility>
int main() {
    typedef std::pair<int, int> II;
    std::pair<II, II> a(II(1, 2), II(3, 4)), b(II(1, 2), II(3, 5));
    std::pair<std::pair<II, II>, II> d(a, II(1, 1)), e(b, II(0, 0));
    std::printf("%d %d\n", d < e, e < d);
    return 0;
}
