#include <cstdio>
#include <vector>

int made = 0, gone = 0;

namespace opt {

struct Base { int b; Base() : b(1) { ++made; } Base(const Base &o) : b(o.b + 1) { ++made; } ~Base() { ++gone; } };
struct Control : Base { int tag; Control() : tag(0) {} };
struct Wrap { int w; Wrap(const Control &c) : w(c.tag * 3) {} };
union U { int i; float f; };
struct Agg { int a; double d; };
struct Ins { int op; };
struct Entry { Ins ins; };

template <class E> struct Flow {
    int named = 0;
    template <class Fn> void sliced(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const Base b = controlOf(s[k].ins); named += f(k) * b.b; }
    }
    template <class Fn> void wrapped(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const Wrap w = controlOf(s[k].ins); named += f(k) * w.w; }
    }
    template <class Fn> void consted(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { Control c = constOf(s[k].ins); c.tag++; named += f(k) * c.tag; }
    }
    template <class Fn> void unioned(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const U u = unionOf(s[k].ins); named += f(k) * u.i; }
    }
    template <class Fn> void agged(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const Agg a = aggOf(s[k].ins); named += f(k) * (a.a + static_cast<int>(a.d * 2)); }
    }
    template <class Fn> void based(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const Base &rb = controlOf(s[k].ins); named += f(k) * rb.b; }
    }
};

Control controlOf(const Ins &i) { Control c; c.tag = i.op; return c; }
const Control constOf(const Ins &i) { Control c; c.tag = i.op + 10; return c; }
U unionOf(const Ins &i) { U u; u.i = i.op * 7; return u; }
Agg aggOf(const Ins &i) { Agg a = { i.op, i.op + 0.5 }; return a; }

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4, 2, 4 };
    for (int op : ops) { opt::Entry e; e.ins.op = op; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.sliced(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    f.wrapped(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    f.consted(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    f.unioned(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    f.agged(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    f.based(v, weight); std::printf("%d live=%d made=%d\n", f.named, made - gone, made);
    return 0;
}
