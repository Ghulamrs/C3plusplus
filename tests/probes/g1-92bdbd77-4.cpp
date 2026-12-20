#include <cstdio>
#include <string>
#include <vector>
int ctors = 0, copies = 0, moves = 0, dtors = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) { ++ctors; }
    Tr(const Tr &o) : v(o.v) { ++copies; }
    Tr(Tr &&o) : v(o.v) { ++moves; o.v = -1; }
    ~Tr() { ++dtors; }
};
struct Region { Tr target; };
struct Pad { int call; Tr pad; Tr second; };
static int sum(Pad p) { return p.call + p.pad.v + p.second.v; }
static int sumRef(const Pad &p) { return p.call + p.pad.v + p.second.v; }
template <class E> struct Flow {
    template <class Fn> int pads(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        std::vector<Pad> out;
        out.reserve(16);
        int k = 3;
        for (std::size_t q = 0; q < s.size(); ++q)
            if (keep(s[q].v))
                for (const Region &r : regions) out.push_back(Pad{k, r.target, Tr(4)});
        int n = 0;
        for (std::size_t q = 0; q < out.size(); ++q) n += out[q].call + out[q].pad.v + out[q].second.v;
        return n;
    }
    template <class Fn> int args(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        int n = 0, k = 2;
        for (std::size_t q = 0; q < s.size(); ++q)
            if (keep(s[q].v))
                for (const Region &r : regions) {
                    n += sum(Pad{k, r.target, r.target});
                    n += sumRef(Pad{k, r.target, Tr(9)});
                    const Pad &held = Pad{k, r.target, Tr(1)};
                    n += held.pad.v + held.call;
                }
        return n;
    }
};
struct Entry { int v; };
struct Odd { bool operator()(int v) const { return v % 2 != 0; } };
int main() {
    {
        std::vector<Entry> v(3);
        v[0].v = 1; v[1].v = 2; v[2].v = 3;
        std::vector<Region> rg(2);
        rg[0].target.v = 20; rg[1].target.v = 300;
        ctors = copies = moves = dtors = 0;
        Flow<Entry> f;
        int a = f.pads(v, Odd(), rg);
        std::printf("%d ctors=%d copies=%d moves=%d dtors=%d\n", a, ctors, copies, moves, dtors);
        int b = f.args(v, Odd(), rg);
        std::printf("%d ctors=%d copies=%d moves=%d dtors=%d\n", b, ctors, copies, moves, dtors);
    }
    std::printf("live=%d\n", ctors + copies + moves - dtors);
    return 0;
}
