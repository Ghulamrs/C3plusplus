#include <cstdio>
#include <vector>
#include <string>
struct Table {
    static std::vector<int> ids(unsigned n) { std::vector<int> out(n, 7); return out; }
    static std::string name(unsigned n) { return std::string(n, 'x'); }
};
struct Rec { unsigned n; };
template <class R> unsigned total(const R &r) {
    std::vector<int> v = Table::ids(r.n);
    std::string s = Table::name(r.n);
    return (unsigned)v.size() + (unsigned)s.size();
}
int main() {
    Rec r; r.n = 40;
    unsigned t = 0;
    for (int i = 0; i < 1000; i++) t += total(r);
    std::printf("%u\n", t);
    return 0;
}
