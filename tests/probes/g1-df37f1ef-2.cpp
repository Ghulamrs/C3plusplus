#include <cstdio>
#include <vector>

int copies = 0, dtors = 0;

namespace opt {

struct DirBase { int k; bool begins() const { return k == 1; } virtual int kind() const { return 1; } DirBase() : k(0) {} };
struct Dir : DirBase {
    int kind() const { return 2; }
    template <class T> T scaled(T x) const { return static_cast<T>(x * k); }
    struct Deep { int z; int get() const { return z; } } deep;
};
struct Dir2 : Dir { int kind() const { return 3; } };
struct Entry {
    Dir dir; Dir2 dir2; int id;
    Entry() : id(0) {}
    Entry(const Entry &o) : dir(o.dir), dir2(o.dir2), id(o.id) { ++copies; }
    ~Entry() { ++dtors; }
};

template <class E> struct Bag {
    std::vector<E> v;
    E operator[](std::size_t k) const { return v[k]; }
    std::size_t size() const { return v.size(); }
};

template <class E> struct Flow {
    long long depth = 0;
    template <class Fn> void base(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) if (s[k].dir.begins()) depth += f(k);
    }
    template <class Fn> void virt(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.kind() + s[k].dir2.kind() * f(k);
    }
    template <class Fn> void tmpl(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.scaled(f(k)) + static_cast<int>(s[k].dir.scaled(2.5) * 2);
    }
    template <class Fn> void deep(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.deep.get() * f(k);
    }
    template <class Fn> void temp(const Bag<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) if (s[k].dir.begins()) depth += f(k) + s[k].dir.deep.get();
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    opt::Bag<opt::Entry> b;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) { opt::Entry e; e.dir.k = k; e.dir.deep.z = k + 2; b.v.push_back(e); }
    copies = dtors = 0;
    opt::Flow<opt::Entry> f;
    f.base(b.v, weight); std::printf("%lld c=%d d=%d\n", f.depth, copies, dtors);
    f.virt(b.v, weight); std::printf("%lld c=%d d=%d\n", f.depth, copies, dtors);
    f.tmpl(b.v, weight); std::printf("%lld c=%d d=%d\n", f.depth, copies, dtors);
    f.deep(b.v, weight); std::printf("%lld c=%d d=%d\n", f.depth, copies, dtors);
    f.temp(b, weight); std::printf("%lld c=%d d=%d\n", f.depth, copies, dtors);
    return 0;
}
