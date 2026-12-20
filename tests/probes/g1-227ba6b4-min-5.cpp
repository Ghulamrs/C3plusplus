#include <cstdio>
namespace ns { struct Table { static long twice(long v) { return v * 2; } }; }
int main() {
    std::printf("%ld\n", ::ns::Table::twice(4));
    return 0;
}
