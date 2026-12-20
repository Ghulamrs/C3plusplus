#include <cstdio>
#include <utility>
int main() {
    typedef std::pair<int, int> II;
    std::pair<II, II> a(II(1, 2), II(3, 4)), b(II(1, 2), II(3, 5));
    std::printf("%d %d\n", a < b, b < a);
    return 0;
}
