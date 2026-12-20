#include <cstdio>
#include <vector>

int made = 0, gone = 0;

namespace opt {

struct Base { int b; Base() : b(1) { ++made; } Base(const Base &o) : b(o.b) { ++made; } virtual ~Base() { ++gone; } virtual int id() const { return 1; } };
struct Control : Base { int tag; Control() : tag(0) {} int id() const { return 2; } };
struct Wrap { int w; Wrap(const Control &c) : w(c.tag * 3) {} };
union U { int i; float f; };
struct Agg { int a; double d; };

template <class E> struct Flow {
    int named = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const Base b = controlOf(s[k].ins);
            const Wrap w = controlOf(s[k].ins);
            const Control c = constOf(s[k].ins);
            const U u = unionOf(s[k].ins);
            const Agg a = aggOf(s[k].ins);
            const Base &rb = controlOf(s[k].ins);
            named += f(k) * (b.id() * 1000 + rb.id() * 100 + w.w + c.tag + u.i + a.a + static_cast<int>(a.d));
        }
    }
};

struct Ins { int op; };
struct Entry { Ins ins; };

Control controlOf(const Ins &i) { Control c; c.tag = i.op; return c; }
const Control constOf(const Ins &i) { Control c; c.tag = i.op + 10; return c; }
U unionOf(const Ins &i) { U u; u.i = i.op * 7; return u; }
Agg aggOf(const Ins &i) { Agg a = { i.op, i.op + 0.5 }; return a; }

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
    std::printf("%d live=%d\n", f.named, made - gone);
    return 0;
}
