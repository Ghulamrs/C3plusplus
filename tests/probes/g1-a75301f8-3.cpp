#include <cstdio>
#include <map>
#include <string>
#include <vector>
int reads = 0, writes = 0;
struct Table {
    int cells[8];
    int &operator[](int k) { ++writes; return cells[k]; }
    const int &operator[](int k) const { ++reads; return cells[k]; }
    double &operator[](double) { static double d; ++writes; return d; }
};
struct Proxy { int *p; Proxy &operator=(int v) { *p = v * 2; return *this; } operator int() const { return *p; } };
struct Proxied { int cells[8]; Proxy operator[](int k) { Proxy p = { &cells[k] }; return p; } };
struct Entry { std::string label; int v; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void user(const std::vector<E> &s, Fn f) {
        Table t;
        const Table &ct = t;
        Proxied px;
        Table *pt = &t;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            t[k] = k + 1;
            t[k + 4] = ct[k] * 2;
            t[1.5] = 2.5;
            px[k].operator=(k + 3);
            (*pt)[k] += 10;
            total += ct[k + 4] + px[k] + f(k);
        }
        total += t[0] + static_cast<int>(t[0.5] * 2);
    }
    template <class Fn> void keyed(const std::vector<E> &s, Fn f) {
        std::map<std::string, int> byName;
        std::map<int, std::string> names;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            byName["fixed"] = k;
            byName[std::string(k + 1, 'x')] = k * 2;
            names[k] = "abc";
            names[k + 5] = std::string(k, 'q');
        }
        total += byName.size() * 1000 + names.size() * 100 + byName["fixed"] + names[6].size() + f(0);
    }
};
struct One { int operator()(int x) const { return x + 1; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.user(v, One());
    std::printf("%lld r=%d w=%d\n", fl.total, reads, writes);
    fl.keyed(v, One());
    std::printf("%lld\n", fl.total);
    return 0;
}
