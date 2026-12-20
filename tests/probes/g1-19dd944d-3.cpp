#include <cstdio>
#include <vector>
int made = 0, copies = 0, gone = 0;
struct Effects {
    int reads;
    Effects() : reads(1) { ++made; }
    Effects(const Effects &o) : reads(o.reads) { ++made; ++copies; }
    ~Effects() { ++gone; }
};
struct Wide : Effects { int more; };
template <class E> struct FlowOf {
    std::vector<Effects> effects;
    std::vector<E> own;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        effects.assign(s.size(), Effects());
        effects.assign(s.size(), Wide());
        own.assign(s.size(), E());
        own.assign(2, s[0]);
        Effects local;
        local.reads = f(4);
        effects.assign(2, local);
    }
};
struct Entry { int v; Entry() : v(5) {} };
struct One { int operator()(int x) const { return x + 1; } };
int main() {
    {
        std::vector<Entry> v(3);
        v[0].v = 8;
        FlowOf<Entry> fl;
        fl.build(v, One());
        std::printf("%d %d %d %d\n", static_cast<int>(fl.effects.size()), fl.effects[1].reads, static_cast<int>(fl.own.size()), fl.own[1].v);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
