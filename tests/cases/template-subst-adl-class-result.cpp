#include <cstdio>
#include <string>
#include <vector>

namespace opt {

struct Control {
    bool ends = false;
    std::string target;
};

template <class E> struct Flow {
    int ended = 0;
    int named = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const Control c = controlOf(s[k].ins);
            if (c.ends) ended += f(k);
        }
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) {
            d = controlOf(s[k].ins);
            if (!d.target.empty()) named += static_cast<int>(d.target.size());
        }
    }
};

struct Ins { int op; };
struct Entry { Ins ins; };

Control controlOf(const Ins &i) {
    Control c;
    c.ends = i.op >= 3;
    if (i.op == 4) c.target = "L12";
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
    std::printf("%d %d\n", f.ended, f.named);
}
