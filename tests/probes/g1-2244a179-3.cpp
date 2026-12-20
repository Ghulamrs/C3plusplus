#include <cstdio>
#include <vector>

namespace opt {

struct Inner { long long w; char c; };
struct Ins { int op; Inner in; double d; };
struct Base { Ins ins; };
struct Entry : Base { int extra; Ins *p; Ins &r; Entry(Ins &x) : extra(5), p(&x), r(x) {} };

template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            total += f(costOf(s[k].ins));
            total += f(costOf(s[k].ins.in));
            total += f(costOf(s[k].ins.d));
            total += f(costOf(s[k].extra));
            total += f(costOf(s[k].r));
            total += f(costOf(*s[k].p));
            total += f(costOf(s[k].p->in));
        }
    }
};

int costOf(const Ins &i) { return i.op * 10 + 1; }
int costOf(Ins &i) { return i.op * 10 + 2; }
int costOf(const Inner &i) { return static_cast<int>(i.w) + i.c + 100; }
int costOf(Inner &i) { return static_cast<int>(i.w) + i.c + 200; }
int costOf(const double &d) { return static_cast<int>(d * 2) + 1000; }
int costOf(const int &d) { return d + 5000; }
int costOf(int &d) { return d + 9000; }

}

static long long twice(int c) { return 2LL * c; }

int main() {
    opt::Ins shared = { 9, { 40, 2 }, 1.5 };
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4 };
    for (int op : ops) {
        opt::Entry e(shared);
        e.ins.op = op;
        e.ins.in.w = op * 3;
        e.ins.in.c = 1;
        e.ins.d = op + 0.25;
        v.push_back(e);
    }
    opt::Flow<opt::Entry> f;
    f.scan(v, twice);
    std::printf("%lld\n", f.total);
    return 0;
}
