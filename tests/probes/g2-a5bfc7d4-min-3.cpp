#include <cstdio>
#include <utility>
int main() {
    typedef std::pair<int, int> II;
    std::pair<II, II> a(II(1, 2), II(3, 4));
    std::pair<std::pair<II, II>, II> d(a, II(1, 1));
    std::printf("%d\n", d.first.second.second);
    return 0;
}
