#include <cstdio>
#include <vector>
struct Effects {
    int reads;
    Effects() : reads(0) {}
    Effects(const Effects &o) : reads(o.reads) {}
    Effects &operator=(const Effects &o) { reads = o.reads; return *this; }
    Effects &operator=(Effects &&o) { reads = o.reads + 1000; return *this; }
};
template <class E> struct Flow {
    std::vector<Effects> effects;
    template <class Fn> void build(const E &e, Fn effectsOf) {
        effects.resize(1);
        effects[0] = effectsOf(e.v);
    }
};
struct Entry { int v; };
struct ConstWeigh { const Effects operator()(int v) const { Effects f; f.reads = v; return f; } };
int main() {
    Entry e = { 5 };
    Flow<Entry> fl;
    fl.build(e, ConstWeigh());
    std::printf("%d\n", fl.effects[0].reads);
    return 0;
}
