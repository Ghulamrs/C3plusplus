#include <cstdio>
#include <chrono>
int main() {
    typedef std::chrono::time_point<std::chrono::steady_clock, std::chrono::milliseconds> point;
    point a(std::chrono::milliseconds(2500)), b(std::chrono::milliseconds(700));
    std::printf("%d\n", (int)(b <= a) + (int)(a > b) + (int)(a >= b));
    return 0;
}
