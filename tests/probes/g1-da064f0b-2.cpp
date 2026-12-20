#include <cstdio>
#include <string>
#include <vector>
int made = 0, gone = 0, copies = 0;
namespace q {
struct Control { bool ends; std::string target; Control() : ends(false) { ++made; } Control(const Control &o) : ends(o.ends), target(o.target) { ++made; ++copies; } ~Control() { ++gone; } };
struct Ins { int op = 0; Ins() {} Ins(const Ins &o) : op(o.op) { ++copies; } };
struct Entry { Ins ins; };
template <class E> int byValue(const std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = valueOf(s[k].ins);
        if (c.ends) n += 1 + static_cast<int>(c.target.size());
    }
    return n;
}
template <class E> int chained(const std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = again(controlOf(s[k].ins));
        const Control d = again(c);
        if (d.ends) n += 1 + static_cast<int>(d.target.size());
    }
    return n;
}
template <class E> int thrown(const std::vector<E> &s) {
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Control c = controlOf(s[k].ins);
        const Control d = mayThrow(s[k].ins);
        n += c.ends + d.ends;
    }
    return n;
}
Control valueOf(Ins i) { Control c; c.ends = i.op > 0; if (i.op == 2) c.target = "L12"; return c; }
Control controlOf(const Ins &i) { Control c; c.ends = i.op > 0; if (i.op == 2) c.target = "L12"; return c; }
Control again(const Control &c) { Control r; r.ends = c.ends; r.target = c.target + "+"; return r; }
Control mayThrow(const Ins &i) { Control c; if (i.op == 1) throw 9; c.ends = true; return c; }
}
int main() {
    std::vector<q::Entry> v(4);
    v[0].ins.op = 2; v[1].ins.op = 1;
    copies = 0;
    int a = q::byValue(v); std::printf("%d live=%d copies=%d\n", a, made - gone, copies);
    int b = q::chained(v); std::printf("%d live=%d copies=%d\n", b, made - gone, copies);
    try { q::thrown(v); } catch (int x) { std::printf("caught %d live=%d copies=%d\n", x, made - gone, copies); }
    return 0;
}
