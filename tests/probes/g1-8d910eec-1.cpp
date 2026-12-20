#include <cstdio>
#include <vector>
int copyAssigns = 0, moveAssigns = 0;
struct Effects {
    int reads; int writes;
    Effects() : reads(0), writes(0) {}
    Effects(int r, int w) : reads(r), writes(w) {}
    Effects(const Effects &o) : reads(o.reads), writes(o.writes) {}
    Effects &operator=(const Effects &o) { reads = o.reads; writes = o.writes; ++copyAssigns; return *this; }
    Effects &operator=(Effects &&o) { reads = o.reads + 1000; writes = o.writes; ++moveAssigns; return *this; }
};
template <class E> struct Flow {
    std::vector<Effects> effects;
    Effects one;
    template <class Fn> void build(const std::vector<E> &s, Fn effectsOf) {
        effects.resize(s.size());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.v);
        }
    }
    template <class Fn> void single(const std::vector<E> &s, Fn effectsOf) {
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            one = effectsOf(e.v);
        }
    }
};
struct Entry { int v; };
struct Weigh { Effects operator()(int v) const { return Effects(v, v * 2); } };
struct ConstWeigh { const Effects operator()(int v) const { return Effects(v, v * 2); } };
struct RefWeigh { Effects held; Effects &operator()(int v) { held.reads = v; held.writes = v * 3; return held; } };
static Effects plain(int v) { return Effects(v, v * 5); }
static const Effects cplain(int v) { return Effects(v, v * 5); }
template <class Fn> static void go(const char *name, Fn fn) {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    Flow<Entry> fl;
    copyAssigns = moveAssigns = 0;
    fl.build(v, fn);
    fl.single(v, fn);
    int t = fl.one.reads;
    for (std::size_t q = 0; q < fl.effects.size(); ++q) t += fl.effects[q].reads + fl.effects[q].writes;
    std::printf("%s %d copy=%d move=%d\n", name, t, copyAssigns, moveAssigns);
}
int main() {
    go("value", Weigh());
    go("const", ConstWeigh());
    go("ref", RefWeigh());
    go("fn", plain);
    go("cfn", cplain);
    return 0;
}
