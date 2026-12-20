#include <cstdio>
#include <chrono>
int main() {
    std::chrono::hours h(3);
    std::chrono::minutes sum = h + std::chrono::minutes(5);
    std::printf("%lld\n", (long long)sum.count());
    return 0;
}
