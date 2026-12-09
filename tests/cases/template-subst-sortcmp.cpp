// std::sort and std::stable_sort over two comparator classes, a lambda and __sort_less of two types: each deduced call
// (algorithm:127, :170, :232, :245) sees candidates over the other comparators, none of which converts to its own (m8r5k42).
#include <cstdio>
#include <algorithm>

struct ByVal {
    bool operator()(int a, int b) const { return a < b; }
};
struct Rev {
    bool operator()(int a, int b) const { return a > b; }
};

static void show(const int *v) {
    for (int i = 0; i < 20; i++) std::printf(i == 0 ? "%d" : " %d", v[i]);
    std::printf("\n");
}

int main() {
    int a[20], b[20], e[20];
    double d[20];
    for (int i = 0; i < 20; i++) {
        a[i] = (i * 7) % 20;
        b[i] = (i * 11) % 20;
        e[i] = (i * 13) % 20;
        d[i] = ((i * 3) % 20) / 2.0;
    }
    std::sort(a, a + 20, ByVal());
    show(a);
    std::sort(b, b + 20, Rev());
    show(b);
    std::stable_sort(a, a + 20, Rev());
    show(a);
    std::sort(d, d + 20);
    std::printf("%g %g\n", d[0], d[19]);
    std::sort(e, e + 20, [](int x, int y) { return x < y; });
    std::stable_sort(e, e + 20);
    show(e);
    return 0;
}
