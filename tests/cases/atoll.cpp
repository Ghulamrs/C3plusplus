// std::atoll: a 64-bit number from text, its sign and leading spaces read, its trailing text left.
#include <cstdio>
#include <cstdlib>

int main() {
    std::printf("%lld %lld %lld %lld\n", std::atoll("9000000000"), std::atoll("  -123456789012x"), std::atoll("+7"), std::atoll("q"));
    return 0;
}
