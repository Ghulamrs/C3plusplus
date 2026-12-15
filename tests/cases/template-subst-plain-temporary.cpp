// R5: std::sort and std::stable_sort with no comparator - `__sort_less<T>()`, a class no constructor builds, its temporary
// the read's zeroed bytes in the made body.
#include <cstdio>
#include <algorithm>

struct Key {
    int k;
    bool operator<(const Key &o) const { return k < o.k; }
};

int main() {
    int a[9];
    double d[9];
    Key s[9];
    for (int i = 0; i < 9; i++) {
        a[i] = (i * 5) % 9;
        d[i] = ((i * 4) % 9) / 2.0;
        s[i].k = (i * 7) % 9;
    }
    std::sort(a, a + 9);
    std::stable_sort(d, d + 9);
    std::sort(s, s + 9);
    for (int i = 0; i < 9; i++) std::printf(i == 0 ? "%d" : " %d", a[i]);
    std::printf("\n");
    for (int i = 0; i < 9; i++) std::printf(i == 0 ? "%g" : " %g", d[i]);
    std::printf("\n");
    for (int i = 0; i < 9; i++) std::printf(i == 0 ? "%d" : " %d", s[i].k);
    std::printf("\n");
    return 0;
}
