#include <chrono>
#include <cstdio>

int main() {
    std::chrono::steady_clock::time_point a(std::chrono::nanoseconds(5000));
    std::chrono::steady_clock::time_point b(std::chrono::nanoseconds(1500));
    std::chrono::nanoseconds d = a - b;
    std::printf("%lld\n", (long long)d.count());
    return 0;
}
