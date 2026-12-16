#include <cstdio>
#include <string>
#include <vector>
struct Region { std::string target; };
struct Pad { int call; std::string pad; };
template <class E> struct Flow {
    template <class Fn> int pads(const std::vector<E> &s, Fn keep, const std::vector<Region> &regions) {
        std::vector<Pad> out;
        for (int k = 0; k < static_cast<int>(s.size()); ++k)
            if (keep(s[k].v))
                for (const Region &r : regions) out.push_back(Pad{k, r.target});
        int n = 0;
        for (std::size_t q = 0; q < out.size(); ++q) n += out[q].call + static_cast<int>(out[q].pad.size());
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
    std::printf("%d\n", f.pads(v, Odd(), rg));
}
