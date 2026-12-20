#include <cstdio>
#include <vector>

int copyAssigns = 0, valueAssigns = 0, ctors = 0, dtors = 0;

namespace opt {

struct OnlyCopy {
    int tag;
    OnlyCopy() : tag(0) { ++ctors; }
    OnlyCopy(const OnlyCopy &o) : tag(o.tag) { ++ctors; }
    OnlyCopy &operator=(const OnlyCopy &o) { tag = o.tag; ++copyAssigns; return *this; }
    ~OnlyCopy() { ++dtors; }
};
struct ByValue {
    int tag;
    ByValue() : tag(0) { ++ctors; }
    ByValue(const ByValue &o) : tag(o.tag + 100) { ++ctors; }
    ByValue(ByValue &&o) : tag(o.tag + 1) { ++ctors; }
    ByValue &operator=(ByValue o) { tag = o.tag; ++valueAssigns; return *this; }
    ~ByValue() { ++dtors; }
};
struct Ins { int op; };
struct Entry { Ins ins; };

template <class E> struct Flow {
    int named = 0;
    OnlyCopy held;
    template <class Fn> void onlyCopy(const std::vector<E> &s, Fn f) {
        OnlyCopy d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = copyOf(s[k].ins); named += d.tag + f(k); }
    }
    template <class Fn> void byValue(const std::vector<E> &s, Fn f) {
        ByValue d;
        for (std::size_t k = 0; k < s.size(); ++k) { d = valueOf(s[k].ins); named += d.tag + f(k); }
    }
    template <class Fn> void member(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { held = copyOf(s[k].ins); named += held.tag + f(k); }
    }
    template <class Fn> void pointed(const std::vector<E> &s, Fn f, OnlyCopy *p, std::vector<OnlyCopy> &out) {
        for (std::size_t k = 0; k < s.size(); ++k) { *p = copyOf(s[k].ins); out[k] = copyOf(s[k].ins); named += p->tag + out[k].tag + f(k); }
    }
};

OnlyCopy copyOf(const Ins &i) { OnlyCopy c; c.tag = i.op; return c; }
ByValue valueOf(const Ins &i) { ByValue c; c.tag = i.op; return c; }

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ops[] = { 1, 3, 4, 2, 4 };
    for (int op : ops) { opt::Entry e; e.ins.op = op; v.push_back(e); }
    {
        opt::Flow<opt::Entry> f;
        f.onlyCopy(v, weight); std::printf("%d copy=%d value=%d live=%d\n", f.named, copyAssigns, valueAssigns, ctors - dtors);
        f.byValue(v, weight); std::printf("%d copy=%d value=%d live=%d\n", f.named, copyAssigns, valueAssigns, ctors - dtors);
        f.member(v, weight); std::printf("%d copy=%d value=%d live=%d\n", f.named, copyAssigns, valueAssigns, ctors - dtors);
        opt::OnlyCopy one; std::vector<opt::OnlyCopy> out(5);
        f.pointed(v, weight, &one, out); std::printf("%d copy=%d value=%d live=%d\n", f.named, copyAssigns, valueAssigns, ctors - dtors);
    }
    std::printf("live=%d\n", ctors - dtors);
    return 0;
}
