#include <chrono>
#include <cstdio>

int main() {
    std::chrono::milliseconds m(2500);
    std::chrono::microseconds u = m;
    std::chrono::duration<double> s = m;
    std::printf("%lld %.1f\n", static_cast<long long>(u.count()), s.count());
    return 0;
}
