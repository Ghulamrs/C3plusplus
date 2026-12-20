#include <cstdio>
#include <vector>

namespace opt {

struct Dir {
    int k;
    int begins() const { return k == 1 ? 1 : 0; }
    int begins() { return k == 1 ? 10 : 100; }
};
struct Entry { Dir dir; mutable Dir mdir; };

template <class E> struct Flow {
    int depth = 0;
    template <class Fn> void constRef(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const E &e = s[k];
            depth += e.dir.begins() * f(k) + e.mdir.begins();
        }
    }
    template <class Fn> void plainRef(std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            E &e = s[k];
            const E &c = s[k];
            depth += e.dir.begins() * f(k) + c.dir.begins() + c.mdir.begins();
        }
    }
    template <class Fn> void pointer(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const E *e = &s[k];
            depth += e->dir.begins() * f(k) + e->mdir.begins() + (*e).dir.begins();
        }
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) { opt::Entry e; e.dir.k = k; e.mdir.k = 1 - k; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.constRef(v, weight); std::printf("%d\n", f.depth);
    f.plainRef(v, weight); std::printf("%d\n", f.depth);
    f.pointer(v, weight); std::printf("%d\n", f.depth);
    return 0;
}
