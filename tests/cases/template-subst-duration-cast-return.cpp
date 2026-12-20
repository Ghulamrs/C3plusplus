#include <chrono>
#include <cstdio>

int main() {
    std::chrono::milliseconds m(2500);
    std::chrono::seconds s = std::chrono::duration_cast<std::chrono::seconds>(m);
    std::chrono::duration<double> f = std::chrono::duration_cast<std::chrono::duration<double> >(m);
    std::chrono::microseconds u = std::chrono::duration_cast<std::chrono::microseconds>(s);
    std::printf("%lld %.1f %lld\n", static_cast<long long>(s.count()), f.count(), static_cast<long long>(u.count()));
    return 0;
}
