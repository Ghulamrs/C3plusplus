#include <cstdio>
#include <string>
#include <vector>
struct Region { std::string target; };
struct Pad { int call; std::string pad; };
struct Base { int b; };
struct Three { char c; long long w; const char *t; };
union Un { int i; double d; };
template <class E> struct Flow {
    template <class Fn> int pads(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        std::vector<Pad> out;
        const std::string fixed = "xyz";
        static const int bias = 2;
        for (int k = 0; k < static_cast<int>(s.size()); ++k)
            if (keep(s[k].v))
                for (const Region &r : regions) {
                    out.push_back(Pad{bias, r.target + fixed});
                    out.push_back(Pad{static_cast<int>(r.target.size()), std::string(3, 'q')});
                    out.push_back(Pad{bias * 3});
                    out.push_back(Pad{});
                    out.push_back({bias, fixed});
                }
        int n = 0;
        for (std::size_t q = 0; q < out.size(); ++q) n += out[q].call + static_cast<int>(out[q].pad.size()) * 10;
        return n;
    }
    template <class Fn> long long others(const std::vector<E> &s, Fn keep) {
        long long n = 0;
        for (int k = 0; k < static_cast<int>(s.size()); ++k)
            if (keep(s[k].v)) {
                n += Three{'a', 1LL << 40, "hey"}.w + Three{'b'}.c + Three{'c', 5, "hey"}.t[1];
                n += Un{7}.i + Base{9}.b;
                std::vector<Three> ts;
                ts.push_back(Three{'d', 6, "w"});
                n += ts.back().w;
            }
        return n;
    }
};
struct Entry { int v; };
struct Odd { bool operator()(int v) const { return v % 2 != 0; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].target = "ab"; rg[1].target = "c";
    Flow<Entry> f;
    std::printf("%d %lld\n", f.pads(v, Odd(), rg), f.others(v, Odd()));
    return 0;
}
