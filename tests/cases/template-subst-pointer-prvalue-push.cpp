#include <cstdio>
#include <vector>
struct Region { int size; };
template <class E> int opened(const std::vector<E> &s, const std::vector<Region> &regions) {
    std::vector<const Region *> at;
    for (std::size_t k = 0; k < s.size(); ++k)
        if (s[k].v % 2 != 0)
            for (const Region &r : regions) at.push_back(&r);
    int n = 0;
    for (std::size_t q = 0; q < at.size(); ++q) n += at[q]->size;
    return n;
}
struct Entry { int v; };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].size = 2; rg[1].size = 5;
    std::printf("%d\n", opened(v, rg));
}
