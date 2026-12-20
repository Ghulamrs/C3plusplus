#include <cstdio>
#include <vector>

int copyAssigns = 0, moveAssigns = 0, ctors = 0, dtors = 0;

namespace opt {

struct Control {
    int tag;
    Control() : tag(0) { ++ctors; }
    Control(const Control &o) : tag(o.tag) { ++ctors; }
    Control &operator=(const Control &o) { tag = o.tag; ++copyAssigns; return *this; }
    Control &operator=(Control &&o) { tag = o.tag + 1000; ++moveAssigns; return *this; }
    ~Control() { ++dtors; }
};
struct Ins { int op; };
struct Entry { Ins ins; };

template <class E> struct Flow {
    int named = 0;
    template <class Fn> void plain(const std::vector<E> &s, Fn f) {
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = controlOf(s[k].ins); named += d.tag + f(k); }
    }
    template <class Fn> void consted(const std::vector<E> &s, Fn f) {
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = constOf(s[k].ins); named += d.tag + f(k); }
    }
};

Control controlOf(const Ins &i) { Control c; c.tag = i.op; return c; }
const Control constOf(const Ins &i) { Control c; c.tag = i.op + 10; return c; }

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4, 2, 4 };
    for (int op : ops) { opt::Entry e; e.ins.op = op; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.plain(v, weight);
    std::printf("%d copy=%d move=%d live=%d\n", f.named, copyAssigns, moveAssigns, ctors - dtors);
    f.consted(v, weight);
    std::printf("%d copy=%d move=%d live=%d\n", f.named, copyAssigns, moveAssigns, ctors - dtors);
    return 0;
}
