#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct Entry { std::string label; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            at[k] = k;
        }
        total = static_cast<int>(at.size()) + f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    v[0].label = "a"; v[1].label = "b"; v[2].label = "a";
    Flow<Entry> fl;
    fl.build(v, One());
    std::printf("%d\n", fl.total);
}
