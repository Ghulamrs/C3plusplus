#include <cstdio>
#include <string>
#include <vector>

namespace opt {

struct Control {
    bool ends = false;
    std::string target;
    long long big[3] = { 1, 2, 3 };
};

struct Ins { int op; };
struct Entry { Ins ins; };

template <class E> struct Flow {
    int ended = 0;
    long long named = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const Control c = controlOf(s[k].ins, f(k));
            const Control d = controlOf(s[k].ins);
            const Control e = controlOf(controlOf(s[k].ins), s[k].ins);
            if (c.ends) ended += f(k);
            named += static_cast<int>(c.target.size()) + d.big[1] + e.big[2] + static_cast<int>(e.target.size()) * 100;
        }
    }
    template <class Fn> Control last(const std::vector<E> &s, Fn f) {
        Control r = controlOf(s[s.size() - 1].ins, f(0));
        return r;
    }
};

Control controlOf(const Ins &i, int extra = 2) {
    Control c;
    c.ends = i.op >= 3;
    if (i.op == 4) c.target = "L12";
    c.big[1] = extra;
    return c;
}
Control controlOf(Control c, const Ins &i) { c.big[2] += i.op; c.target += "x"; return c; }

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
    opt::Control c = f.last(v, weight);
    std::printf("%d %lld %s %lld\n", f.ended, f.named, c.target.c_str(), c.big[1]);
    return 0;
}
