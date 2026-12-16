#include <vector>
#include <cstdio>
static int total(const std::vector<int> &v) { return static_cast<int>(v.size()); }
template <class E> struct G {
    int n = 0;
    template <class F> void build(const std::vector<int> &s, F f) {
        struct Throw { int call; int pad; };
        std::vector<Throw> throws;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            Throw t;
            t.call = k;
            t.pad = s.at(k);
            if (f(s[k])) throws.push_back(t);
        }
        for (const Throw &t : throws) n += t.call + t.pad;
    }
};
int main() {
    G<int> g;
    std::vector<int> v{1, 2, 3, 4};
    g.build(v, [](int x) { return x % 2 == 0; });
    std::printf("%d %d\n", g.n, total(v));
}
