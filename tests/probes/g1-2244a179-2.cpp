#include <cstdio>
#include <vector>

int copies = 0, moves = 0, dtors = 0;

namespace opt {

struct Ins {
    int op;
    Ins() : op(0) {}
    Ins(const Ins &o) : op(o.op) { ++copies; }
    Ins(Ins &&o) : op(o.op) { ++moves; }
    Ins &operator=(const Ins &o) { op = o.op; return *this; }
    ~Ins() { ++dtors; }
};
struct Entry { Ins ins; Ins pair[2]; };

template <class E> struct Bag {
    std::vector<E> v;
    E operator[](std::size_t k) const { return v[k]; }
    E &operator[](std::size_t k) { return v[k]; }
    std::size_t size() const { return v.size(); }
};

template <class E> struct Flow {
    int total = 0;
    template <class Fn> void scan(const Bag<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) total += f(costOf(s[k].ins));
    }
    template <class Fn> void scanm(Bag<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) total += f(costOf(s[k].ins));
    }
    template <class Fn> void scanv(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) total += f(byValue(s[k].ins));
    }
};

int costOf(const Ins &i) { return i.op * 10 + 1; }
int costOf(Ins &&i) { return i.op * 1000 + 3; }
int byValue(Ins i) { return i.op + 7; }
int first(const Ins *p) { return p[1].op; }

}

static int twice(int c) { return 2 * c; }

int main() {
    {
        opt::Bag<opt::Entry> b;
        const int ops[] = { 1, 3, 4 };
        for (int op : ops) {
            opt::Entry e;
            e.ins.op = op;
            e.pair[1].op = op * 2;
            b.v.push_back(e);
        }
        copies = moves = dtors = 0;
        opt::Flow<opt::Entry> f;
        f.scan(b, twice);
        std::printf("%d c%d m%d d%d\n", f.total, copies, moves, dtors);
        f.scanm(b, twice);
        std::printf("%d c%d m%d d%d\n", f.total, copies, moves, dtors);
        f.scanv(b.v, twice);
        std::printf("%d c%d m%d d%d\n", f.total, copies, moves, dtors);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
