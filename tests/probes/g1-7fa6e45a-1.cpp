#include <cstdio>
#include <set>
#include <vector>
struct Region { int size; };
enum Color { Red, Green = 5 };
template <class E> long long opened(const std::vector<E> &s, const std::vector<Region> &regions) {
    std::vector<const Region *> at;
    std::vector<long long> wide;
    std::vector<double> dbl;
    std::vector<char> chars;
    std::vector<bool> bits;
    std::vector<Color> cols;
    std::set<int> seen;
    int local = 4;
    for (std::size_t k = 0; k < s.size(); ++k)
        if (s[k].v % 2 != 0)
            for (const Region &r : regions) {
                at.push_back(&r);
                at.push_back(nullptr);
                at.push_back(0);
                wide.push_back(r.size + 1);
                wide.push_back(local);
                wide.push_back(1LL << 40);
                dbl.push_back(r.size);
                dbl.push_back(2.5f);
                chars.push_back(65 + r.size);
                bits.push_back(r.size > 3);
                bits.push_back(local);
                cols.push_back(Green);
                cols.push_back(static_cast<Color>(r.size));
                seen.insert(r.size * 2);
                seen.insert(local + r.size);
            }
    long long n = 0;
    for (std::size_t q = 0; q < at.size(); ++q) n += at[q] ? at[q]->size : 1000;
    for (std::size_t q = 0; q < wide.size(); ++q) n += wide[q];
    for (std::size_t q = 0; q < dbl.size(); ++q) n += static_cast<long long>(dbl[q] * 2);
    for (std::size_t q = 0; q < chars.size(); ++q) n += chars[q] + bits[q] + cols[q];
    return n + static_cast<long long>(seen.size()) * 1000000;
}
struct Entry { int v; };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].size = 2; rg[1].size = 5;
    std::printf("%lld\n", opened(v, rg));
    return 0;
}
