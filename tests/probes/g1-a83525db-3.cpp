#include <cstdio>
#include <vector>

namespace opt {

struct Leaf { long long w; long long get(int add = 3) const { return w + add; } static int tag() { return 7; } };
struct Dir {
    int k;
    Leaf leaf;
    bool begins() const { return k == 1; }
    virtual int kind() const { return 1; }
    int operator()(int x) const { return x + k; }
    Dir() : k(0) {}
};
struct DirBase { Dir inherited; };
struct Entry : DirBase { Dir dir; Dir arr[2]; Dir &ref; Dir *ptr; static Dir shared; Entry() : ref(dir), ptr(&dir) {} Entry(const Entry &o) : DirBase(o), dir(o.dir), ref(dir), ptr(&dir) { arr[0] = o.arr[0]; arr[1] = o.arr[1]; } };
Dir Entry::shared;

template <class E> struct Flow {
    long long depth = 0;
    template <class Fn> void a(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const E &e = s[k]; if (e.inherited.begins()) depth += f(k); }
    }
    template <class Fn> void b(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const E &e = s[k]; depth += e.dir.leaf.get() + e.dir.leaf.get(f(k)) + e.dir.leaf.tag(); }
    }
    template <class Fn> void c(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const E &e = s[k]; if (e.arr[1].begins()) depth += f(k); }
    }
    template <class Fn> void d(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const E &e = s[k]; if (e.ref.begins()) depth += f(k); if (e.ptr->begins()) depth += 100; }
    }
    template <class Fn> void g(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { const E &e = s[k]; depth += e.dir.kind() + e.dir(f(k)) + e.shared.begins(); }
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) { opt::Entry e; e.dir.k = k; e.inherited.k = 1 - k; e.arr[1].k = k / 2 + 1; e.dir.leaf.w = k * 1000; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.a(v, weight); std::printf("%lld\n", f.depth);
    f.b(v, weight); std::printf("%lld\n", f.depth);
    f.c(v, weight); std::printf("%lld\n", f.depth);
    f.d(v, weight); std::printf("%lld\n", f.depth);
    f.g(v, weight); std::printf("%lld\n", f.depth);
    return 0;
}
