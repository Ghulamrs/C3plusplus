#include <cstdio>
#include <vector>

int copies = 0, dtors = 0;

namespace opt {

struct Dir {
    int k;
    Dir() : k(0) {}
    Dir(const Dir &o) : k(o.k) { ++copies; }
    ~Dir() { ++dtors; }
    bool begins() const { return k == 1; }
    int bump() { return ++k; }
};
struct Entry { Dir dir; };

template <class E> struct Flow {
    int depth = 0;
    template <class Fn> void copied(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const E e = s[k];
            if (e.dir.begins()) depth += f(k);
        }
    }
    template <class Fn> void copiedMut(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            E e = s[k];
            depth += e.dir.bump() + f(k);
        }
    }
    template <class Fn> void bumped(std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            E &e = s[k];
            depth += e.dir.bump() + f(k);
        }
    }
    template <class Fn> void rvalue(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            const E &e = E(s[k]);
            if (e.dir.begins()) depth += f(k);
        }
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    {
        std::vector<opt::Entry> v;
        const int ks[] = { 1, 0, 1, 2, 1 };
        for (int k : ks) { opt::Entry e; e.dir.k = k; v.push_back(e); }
        copies = dtors = 0;
        opt::Flow<opt::Entry> f;
        f.copied(v, weight); std::printf("%d c=%d d=%d\n", f.depth, copies, dtors);
        f.copiedMut(v, weight); std::printf("%d c=%d d=%d\n", f.depth, copies, dtors);
        f.bumped(v, weight); std::printf("%d c=%d d=%d\n", f.depth, copies, dtors);
        f.rvalue(v, weight); std::printf("%d c=%d d=%d\n", f.depth, copies, dtors);
        std::printf("%d %d\n", v[0].dir.k, v[4].dir.k);
    }
    std::printf("c=%d d=%d\n", copies, dtors);
    return 0;
}
