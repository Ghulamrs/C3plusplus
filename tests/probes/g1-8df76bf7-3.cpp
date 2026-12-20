#include <cstdio>
#include <string>
#include <vector>

int assigns = 0;

namespace opt {

struct Other { int v; };
struct Control {
    bool ends = false;
    std::string target;
    Control &operator=(const Other &o) { target = "other"; ends = o.v > 2; ++assigns; return *this; }
};
struct Derived : Control { int extra = 4; };
struct Ins { int op; };
struct Entry { Ins ins; };

template <class E> struct Flow {
    int named = 0;
    template <class Fn> void fromOther(const std::vector<E> &s, Fn f) {
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = otherOf(s[k].ins); named += static_cast<int>(d.target.size()) + d.ends + f(k); }
    }
    template <class Fn> void fromDerived(const std::vector<E> &s, Fn f) {
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = derivedOf(s[k].ins); named += static_cast<int>(d.target.size()) + d.ends + f(k); }
    }
    template <class Fn> void chained(const std::vector<E> &s, Fn f) {
        Control d, e;
        for (std::size_t k = 0; k < s.size(); ++k) {
            e = d = controlOf(s[k].ins);
            named += static_cast<int>((d = controlOf(s[k].ins)).target.size()) + static_cast<int>(e.target.size()) * 10 + f(k);
        }
    }
    template <class Fn> void self(const std::vector<E> &s, Fn f) {
        Control d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = controlOf(d, s[k].ins); named += static_cast<int>(d.target.size()) + f(k); }
    }
};

Other otherOf(const Ins &i) { Other o = { i.op }; return o; }
Control controlOf(const Ins &i) { Control c; c.ends = i.op >= 3; if (i.op == 4) c.target = "L12"; return c; }
Control controlOf(const Control &c, const Ins &i) { Control r = c; r.target += i.op == 4 ? "ab" : "c"; return r; }
Derived derivedOf(const Ins &i) { Derived c; c.ends = i.op >= 3; if (i.op == 4) c.target = "L1234"; return c; }

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4, 2, 4 };
    for (int op : ops) { opt::Entry e; e.ins.op = op; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.fromOther(v, weight); std::printf("%d %d\n", f.named, assigns);
    f.fromDerived(v, weight); std::printf("%d %d\n", f.named, assigns);
    f.chained(v, weight); std::printf("%d %d\n", f.named, assigns);
    f.self(v, weight); std::printf("%d %d\n", f.named, assigns);
    return 0;
}
