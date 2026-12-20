#include <cstdio>
#include <map>
#include <vector>
struct Entry { int v; int w; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        std::map<int, std::map<int, int> > nested;
        std::map<int, long long> wide;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.v + 1] = k;
            at[e.v * e.w] = k + 1;
            at[f(e.v)] = k + 2;
            at[at[e.v + 1]] = k + 3;
            nested[e.v][e.w] = k + 4;
            wide[e.v] = at[e.w];
            wide[e.w] = at[e.v] = k + 5;
            wide[e.v] += at[e.v + 1] + nested[e.v][e.w];
        }
        for (std::map<int, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 7 + it->first * 100 + it->second;
        for (std::map<int, long long>::iterator it = wide.begin(); it != wide.end(); ++it) total = total * 7 + it->first * 100 + it->second;
        total += static_cast<long long>(nested.size());
    }
};
template <class E> long long freeFn(const std::vector<E> &s) {
    std::map<int, int> at;
    for (std::size_t k = 0; k < s.size(); ++k) { at[s[k].v] = static_cast<int>(k); at[s[k].w]++; }
    long long total = 0;
    for (std::map<int, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 7 + it->first * 100 + it->second;
    return total;
}
struct One { int operator()(int x) const { return x + 20; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 1; v[0].w = 3; v[1].w = 4; v[2].w = 5;
    Flow<Entry> fl;
    fl.build(v, One());
    std::printf("%lld %lld\n", fl.total, freeFn(v));
    return 0;
}
