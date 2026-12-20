#include <cstdio>
#include <chrono>
int main() {
    long long ratio = 3;
    std::chrono::duration<double> fd(2.5);
    std::printf("%g %lld\n", fd.count(), ratio);
    return 0;
}
