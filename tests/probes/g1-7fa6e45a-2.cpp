#include <cstdio>
#include <vector>
int cr = 0, rr = 0, lr = 0, wide = 0, byv = 0;
struct Sink {
    long long sum;
    Sink() : sum(0) {}
    void add(const int &x) { ++cr; sum += x; }
    void add(int &&x) { ++rr; sum += x; x = 0; }
    void addl(int &x) { ++lr; sum += x; }
    void addl(const int &x) { ++cr; sum += x; }
    void wideOnly(const long long &x) { ++wide; sum += x; }
    void two(const int &a, int &&b, const double &c) { sum += a * 100 + b * 10 + static_cast<int>(c * 2); }
    void ptr(const int *const &p) { sum += p ? *p : -1; }
    void dflt(const int &a, const int &b = 7) { sum += a * b; }
    template <class T> void tmpl(const T &x) { sum += static_cast<long long>(x) + sizeof(T) * 1000; }
};
struct Region { int size; };
template <class E> long long run(const std::vector<E> &s, const std::vector<Region> &regions) {
    Sink sink;
    int local = 3;
    const int clocal = 4;
    for (std::size_t k = 0; k < s.size(); ++k)
        if (s[k].v % 2 != 0)
            for (const Region &r : regions) {
                sink.add(r.size + 1);
                sink.add(local);
                sink.add(clocal);
                sink.add(r.size);
                sink.add(static_cast<int>(r.size));
                sink.add('a');
                sink.add(2.9);
                sink.addl(local);
                sink.addl(local + 0);
                sink.wideOnly(r.size * 3);
                sink.wideOnly(local);
                sink.two(r.size + 1, local * 2, 1);
                sink.ptr(&r.size);
                sink.ptr(0);
                sink.dflt(r.size * 2);
                sink.dflt(2, r.size + 1);
            }
    return sink.sum + local;
}
struct Entry { int v; };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].size = 2; rg[1].size = 5;
    long long got = run(v, rg);
    std::printf("%lld cr=%d rr=%d lr=%d wide=%d\n", got, cr, rr, lr, wide);
    return 0;
}
