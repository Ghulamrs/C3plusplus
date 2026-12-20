#include <cstdio>
#include <string>
#include <vector>
int eqs = 0, lts = 0, incs = 0, negs = 0, asgs = 0;
namespace q {
struct Key {
    int v;
    bool operator==(const Key &o) const { ++eqs; return v == o.v; }
    Key operator++(int) { Key old = *this; ++v; ++incs; return old; }
    Key &operator++() { ++v; ++incs; return *this; }
    Key operator-() const { ++negs; Key r = { -v }; return r; }
    Key &operator+=(const Key &o) { v += o.v; ++asgs; return *this; }
};
bool operator<(const Key &a, const Key &b) { ++lts; return a.v < b.v; }
Key operator+(const Key &a, int b) { Key r = { a.v + b }; return r; }
struct Control { bool ends; Key target; };
template <class E> int count(std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = controlOf(s[k].ins);
        for (std::size_t j = k + 1; j < s.size(); ++j) {
            if (s[j].label == c.target) n++;
            if (c.target == s[j].label) n += 2;
            if (s[j].label < s[k].label) n += 4;
            if (controlOf(s[j].ins).target == s[k].label) n += 8;
        }
    }
    return n;
}
template <class E> int mutate(std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        s[k].label++;
        ++s[k].label;
        n += (-s[k].label).v + (s[k].label + 5).v;
        s[k].label += s[0].label;
        s[k].other = s[k].label;
    }
    return n;
}
struct Ins { int op; };
struct Entry { Key label; Key other; Ins ins; };
Control controlOf(const Ins &i) { Control c; c.ends = i.op > 0; c.target.v = i.op; return c; }
}
int main() {
    std::vector<q::Entry> v(4);
    for (int i = 0; i < 4; ++i) { v[i].label.v = 3 - i; v[i].other.v = 0; v[i].ins.op = i % 3; }
    int a = q::count(v), b = q::mutate(v);
    std::printf("%d %d %d %d | %d %d %d %d %d\n", a, b, v[3].label.v, v[2].other.v, eqs, lts, incs, negs, asgs);
    return 0;
}
