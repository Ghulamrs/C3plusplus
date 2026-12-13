#include <cstdio>

constexpr int lowest = -2147483647 - 1;
constexpr int top = 1 << 31;
constexpr long long wide = 2147483647 + 1LL;
constexpr long long shifted = 3LL << 62;
constexpr unsigned wraps = 4294967295u + 1u;
const int late = 2147483647 - 1 + 1;

int main() {
    std::printf("%d %d %lld %lld %u %d\n", lowest, top, wide, shifted, wraps, late);
}
