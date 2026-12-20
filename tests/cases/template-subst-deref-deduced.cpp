#include <cstdio>
#include <map>

int main() {
    std::map<int, int> a, b;
    a[1] = 2; a[3] = 4;
    b[1] = 2; b[3] = 4;
    int same = a == b;
    b[3] = 5;
    std::printf("%d %d %d\n", same, static_cast<int>(a == b), static_cast<int>(a != b));
    return 0;
}
