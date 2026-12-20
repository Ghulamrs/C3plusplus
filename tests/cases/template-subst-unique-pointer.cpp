#include <algorithm>
#include <cstdio>

template <class It> void stepPut(It at, It from) { *++at = *from; *at++ = *from; }

int main() {
    int a[] = { 1, 1, 2, 3, 3, 3, 4 };
    int *end = std::unique(a, a + 7);
    int b[] = { 0, 0, 0, 9 };
    stepPut(b, b + 3);
    std::printf("%d %d %d %d %d\n", static_cast<int>(end - a), a[2], a[3], b[1], b[2]);
    return 0;
}
