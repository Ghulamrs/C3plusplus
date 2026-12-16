#include <cstdio>
#include <vector>

namespace opt {

template <class E> struct Flow {
    int total = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) total += f(costOf(s[k].ins));
    }
};

struct Ins { int op; };
struct Entry { Ins ins; };

int costOf(const Ins &i) { return i.op * 10 + 1; }

}

static int twice(int c) { return 2 * c; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4 };
    for (int op : ops) {
        opt::Entry e;
        e.ins.op = op;
        v.push_back(e);
    }
    opt::Flow<opt::Entry> f;
    f.scan(v, twice);
    std::printf("%d\n", f.total);
}
