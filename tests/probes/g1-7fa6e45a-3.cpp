#include <cstdio>
#include <vector>
int kept = 0;
struct Keeper {
    const int *held[8];
    const double *dheld[8];
    int n;
    Keeper() : n(0) {}
    void keep(const int &x) { held[n++] = &x; }
    int get(const int &x) const { return x; }
    const int &same(const int &x) const { return x; }
    void keepd(const double &x) { dheld[n++] = &x; }
};
struct Region { int size; };
template <class E> long long run(const std::vector<E> &s, std::vector<Region> &regions) {
    Keeper keeper;
    long long sum = 0;
    for (std::size_t k = 0; k < s.size(); ++k)
        if (s[k].v % 2 != 0)
            for (Region &r : regions) {
                keeper.keep(r.size);
                r.size += 10;
                sum += *keeper.held[keeper.n - 1];
                sum += keeper.get(r.size + 1) * 100;
                sum += keeper.same(r.size) + keeper.same(r.size * 2) + keeper.same(5);
                const int &bound = keeper.same(r.size);
                r.size++;
                sum += bound * 10000;
            }
    return sum;
}
template <class E> struct Flow {
    template <class Fn> long long run(const std::vector<E> &s, Fn f, std::vector<Region> &regions) {
        std::vector<int> ints;
        std::vector<const int *> ptrs;
        long long sum = 0;
        for (std::size_t k = 0; k < s.size(); ++k)
            for (Region &r : regions) {
                ints.push_back(f(s[k].v));
                ints.push_back(r.size + 1);
                ptrs.push_back(&r.size);
                ptrs.push_back(&s[k].v);
                ints.insert(ints.begin(), r.size - 1);
            }
        for (std::size_t q = 0; q < ints.size(); ++q) sum += ints[q] * static_cast<int>(q + 1);
        for (std::size_t q = 0; q < ptrs.size(); ++q) sum += *ptrs[q];
        return sum;
    }
};
struct Entry { int v; };
static int twice(int x) { return 2 * x; }
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].size = 2; rg[1].size = 5;
    long long a = run(v, rg);
    Flow<Entry> f;
    std::printf("%lld %lld\n", a, f.run(v, twice, rg));
    return 0;
}
