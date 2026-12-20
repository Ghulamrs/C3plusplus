#include <cstdio>
#include <vector>

int ctors = 0, copies = 0, moves = 0, dtors = 0, calls = 0;

namespace opt {

struct Control {
    bool ends;
    int tag;
    Control() : ends(false), tag(0) { ++ctors; }
    Control(const Control &o) : ends(o.ends), tag(o.tag) { ++copies; }
    Control(Control &&o) : ends(o.ends), tag(o.tag) { ++moves; o.tag = -1; }
    ~Control() { ++dtors; }
};

template <class E> struct Flow {
    int ended = 0;
    int named = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const Control c = controlOf(s[k].ins);
            if (c.ends) ended += f(k);
            named += c.tag;
        }
    }
    template <class Fn> void scan2(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            Control d(controlOf(s[k].ins));
            Control e = controlOf(s[k].ins);
            e.tag += d.tag;
            named += e.tag + f(k);
        }
    }
    template <class Fn> void scan3(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const Control &r = controlOf(s[k].ins);
            named += r.tag + f(k);
        }
    }
};

struct Ins { int op; };
struct Entry { Ins ins; };

Control controlOf(const Ins &i) {
    Control c;
    c.ends = i.op >= 3;
    c.tag = i.op;
    if (++calls == 14) throw 5;
    return c;
}

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4, 2, 4 };
    for (int op : ops) {
        opt::Entry e;
        e.ins.op = op;
        v.push_back(e);
    }
    opt::Flow<opt::Entry> f;
    f.scan(v, weight);
    std::printf("%d %d ctors=%d c=%d m=%d dtors=%d\n", f.ended, f.named, ctors, copies, moves, dtors);
    try { f.scan2(v, weight); } catch (int x) { std::printf("caught %d\n", x); }
    std::printf("%d %d ctors=%d c=%d m=%d dtors=%d\n", f.ended, f.named, ctors, copies, moves, dtors);
    f.scan3(v, weight);
    std::printf("%d %d ctors=%d c=%d m=%d dtors=%d\n", f.ended, f.named, ctors, copies, moves, dtors);
    return 0;
}
