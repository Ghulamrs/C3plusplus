#include <cstdio>
#include <functional>
#include <vector>
int made = 0, gone = 0;
struct Effects {
    int reads; int writes;
    Effects() : reads(0), writes(0) { ++made; }
    Effects(const Effects &o) : reads(o.reads), writes(o.writes) { ++made; }
    ~Effects() { ++gone; }
};
struct Wider : Effects { int more; Wider() : more(9) {} };
template <class E> struct Flow {
    std::vector<Effects> effects;
    template <class Fn> void build(const std::vector<E> &s, Fn effectsOf) {
        effects.resize(s.size());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.v);
        }
    }
    template <class Fn> void two(const std::vector<E> &s, Fn effectsOf) {
        effects.resize(s.size());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.v, 2.5);
        }
    }
};
struct Entry { int v; };
struct Over {
    Effects operator()(int v) const { Effects f; f.reads = v; f.writes = 1; return f; }
    Effects operator()(double v) const { Effects f; f.reads = static_cast<int>(v); f.writes = 100; return f; }
    Effects operator()(int v, double w, int d = 3) { Effects f; f.reads = v * d; f.writes = static_cast<int>(w * 2); return f; }
};
struct Derived { Wider operator()(int v) const { Wider w; w.reads = v; w.writes = 50; return w; } };
struct Thrower { Effects operator()(int v) const { if (v == 2) throw 7; Effects f; f.reads = v; return f; } };
struct Tmpl { template <class T> Effects operator()(T v) const { Effects f; f.reads = static_cast<int>(v); f.writes = sizeof(T); return f; } };
template <class Fn> static void go(const char *name, Fn fn, bool two) {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    int t = 0;
    {
        Flow<Entry> fl;
        try { fl.build(v, fn); } catch (int x) { t += x * 10000; }
        for (std::size_t q = 0; q < fl.effects.size(); ++q) t += fl.effects[q].reads + fl.effects[q].writes;
    }
    std::printf("%s %d live=%d\n", name, t, made - gone);
}
int main() {
    go("over", Over(), false);
    go("derived", Derived(), false);
    go("thrower", Thrower(), false);
    go("tmpl", Tmpl(), false);
    go("lambda", [](int v) { Effects f; f.reads = v; f.writes = 4; return f; }, false);
    go("function", std::function<Effects(int)>(Over()), false);
    std::vector<Entry> v(2);
    v[0].v = 4; v[1].v = 5;
    Flow<Entry> fl;
    fl.two(v, Over());
    std::printf("%d %d\n", fl.effects[1].reads, fl.effects[1].writes);
    return 0;
}
