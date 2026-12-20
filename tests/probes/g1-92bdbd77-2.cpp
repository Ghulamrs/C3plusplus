#include <cstdio>
#include <string>
#include <vector>
int made = 0, gone = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) { ++made; }
    Tr(const Tr &o) : v(o.v) { if (o.v == 300) throw 42; ++made; }
    ~Tr() { ++gone; }
};
struct Region { Tr target; std::string name; };
struct Inner { std::string s; int arr[3]; };
struct Pad { Tr first; Inner in; Tr pad; double d; };
template <class E> struct Flow {
    template <class Fn> int pads(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        std::vector<Pad> out;
        out.reserve(16);
        for (std::size_t q = 0; q < s.size(); ++q)
            if (keep(s[q].v))
                for (const Region &r : regions) out.push_back(Pad{Tr(7), {r.name, {1, 2}}, r.target, 1.5});
        int n = 0;
        for (std::size_t q = 0; q < out.size(); ++q) n += out[q].first.v + out[q].pad.v + static_cast<int>(out[q].in.s.size()) + out[q].in.arr[1] + out[q].in.arr[2];
        return n;
    }
    template <class Fn> Pad one(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        if (keep(s[0].v)) return Pad{Tr(1), {regions[0].name, {4, 5, 6}}, regions[0].target, 2.5};
        return Pad{};
    }
};
struct Entry { int v; };
struct Odd { bool operator()(int v) const { return v % 2 != 0; } };
int main() {
    {
        std::vector<Entry> v(3);
        v[0].v = 1; v[1].v = 2; v[2].v = 3;
        std::vector<Region> rg(2);
        rg[0].target.v = 20; rg[0].name = "ab"; rg[1].target.v = 5; rg[1].name = "c";
        Flow<Entry> f;
        std::printf("%d live=%d\n", f.pads(v, Odd(), rg), made - gone);
        Pad p = f.one(v, Odd(), rg);
        std::printf("%d %s %d %.1f live=%d\n", p.pad.v, p.in.s.c_str(), p.in.arr[2], p.d, made - gone);
        rg[1].target.v = 300;
        try { f.pads(v, Odd(), rg); } catch (int x) { std::printf("caught %d live=%d\n", x, made - gone); }
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
