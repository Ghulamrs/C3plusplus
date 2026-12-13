#include <cstdio>

constexpr int q = false && (2147483647 + 1);
constexpr int r = true || (2147483647 * 2 > 0);
constexpr int s = 1 ? 7 : -2147483647 - 2;
constexpr bool t = 0.0 && (2147483647 + 1);
static_assert(true || (2147483647 + 1 > 0), "or");
int a[false && (2147483647 + 1) ? 1 : 3];

template <int N> struct K { static const int v = N; };

int main() {
    switch (q) {
    case false && (1 << 40): std::printf("case\n"); break;
    default: break;
    }
    std::printf("%d %d %d %d %d %d\n", q, r, s, t, static_cast<int>(sizeof a / sizeof a[0]), K<true || (2147483647 + 1)>::v);
}
