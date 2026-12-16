#include <cstdio>
#include <vector>
namespace opt {
struct Effects { unsigned reads = 0; unsigned writes = 0; bool keep = false; };
struct Ins { int op; };
struct Conv { int scale; };
template <class E> struct FlowOf {
    std::vector<Effects> effects;
    template <class Fn> void build(const std::vector<E> &s, Fn effectsOf) {
        effects.assign(s.size(), Effects());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.ins);
        }
    }
};
struct Entry { Ins ins; };
Effects weigh(const Ins &i, const Conv &c);
struct Flow : FlowOf<Entry> {
    void build(const std::vector<Entry> &s, const Conv &c) { FlowOf<Entry>::build(s, [&c](const Ins &i) { return weigh(i, c); }); }
};
Effects weigh(const Ins &i, const Conv &c) { Effects f; f.reads = i.op; f.writes = i.op * c.scale; return f; }
}
int main() {
    std::vector<opt::Entry> v(3);
    v[0].ins.op = 1; v[1].ins.op = 2; v[2].ins.op = 3;
    opt::Flow fl;
    opt::Conv c = { 2 };
    fl.build(v, c);
    unsigned t = 0;
    for (std::size_t q = 0; q < fl.effects.size(); ++q) t += fl.effects[q].reads + fl.effects[q].writes;
    std::printf("%u\n", t);
}
