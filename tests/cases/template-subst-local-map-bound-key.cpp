#include <cstdio>
#include <map>
#include <vector>
struct Entry { int v; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.v] = k;
        }
        total = static_cast<int>(at.size()) + f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 1;
    Flow<Entry> fl;
    fl.build(v, One());
    std::printf("%d\n", fl.total);
}
