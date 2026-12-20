#include <cstdio>
#include <vector>

namespace opt {

struct Dir {
    int k;
    bool begins() const { return k == 1; }
};

template <class E> struct Flow {
    int depth = 0, most = 0;
    template <class Fn> void scan(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const E &e = s[k];
            if (e.dir.begins()) depth += f(k);
            if (depth > most) most = depth;
        }
    }
};

struct Entry { Dir dir; };

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) {
        opt::Entry e;
        e.dir.k = k;
        v.push_back(e);
    }
    opt::Flow<opt::Entry> f;
    f.scan(v, weight);
    std::printf("%d %d\n", f.depth, f.most);
}
