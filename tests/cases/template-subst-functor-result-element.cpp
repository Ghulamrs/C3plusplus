#include <cstdio>
#include <vector>
struct Effects { int reads; int writes; };
template <class E> struct Flow {
    std::vector<Effects> effects;
    template <class Fn> void build(const std::vector<E> &s, Fn effectsOf) {
        effects.resize(s.size());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.v);
        }
    }
};
struct Entry { int v; };
struct Weigh { Effects operator()(int v) const { Effects f = { v, v * 2 }; return f; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    Flow<Entry> fl;
    fl.build(v, Weigh());
    int t = 0;
    for (std::size_t q = 0; q < fl.effects.size(); ++q) t += fl.effects[q].reads + fl.effects[q].writes;
    std::printf("%d\n", t);
}
