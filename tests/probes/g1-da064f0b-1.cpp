#include <cstdio>
#include <string>
#include <vector>
int made = 0, gone = 0;
namespace q {
struct Control { bool ends; std::string target; Control() : ends(false) { ++made; } Control(const Control &o) : ends(o.ends), target(o.target) { ++made; } ~Control() { ++gone; } };
struct Plain { int a; long long b; };
template <class E> int count(const std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = controlOf(s[k].ins);
        const Plain p = plainOf(s[k].ins);
        if (c.ends) { const Control d = controlOf(s[k].ins); n += 1 + static_cast<int>(d.target.size()); }
        else { Control e = controlOf(s[k].ins); const Control g = controlOf(s[k].ins); n += e.ends + g.ends; }
        n += p.a + static_cast<int>(p.b);
    }
    return n;
}
template <class E> int twoArgs(const std::vector<E> &s, int bias) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = controlOf(s[k].ins, bias, 2.5);
        if (c.ends) n += 1 + static_cast<int>(c.target.size());
        if (controlOf(s[k].ins).ends && controlOf(s[k].ins, 1, 1.0).ends) n += 100;
    }
    return n;
}
struct Ins { int op = 0; };
struct Entry { Ins ins; };
Control controlOf(const Ins &i) { Control c; c.ends = i.op > 0; if (i.op == 2) c.target = "L12"; return c; }
Control controlOf(const Ins &i, int bias, double w) { Control c; c.ends = i.op + bias > w; c.target = "ab"; return c; }
Plain plainOf(const Ins &i) { Plain p = { i.op, i.op * 2LL }; return p; }
}
int main() {
    std::vector<q::Entry> v(4);
    v[0].ins.op = 2; v[1].ins.op = 1;
    int a = q::count(v), b = q::twoArgs(v, 2);
    std::printf("%d %d live=%d\n", a, b, made - gone);
    std::vector<q::Ins> w(3);
    return 0;
}
