#include <cstdio>
#include <string>
#include <vector>

namespace opt {

struct Dir {
    int k;
    std::string name;
    const std::string &label() const { return name; }
    std::string copy() const { return name + "!"; }
    const char *text() const { return name.c_str(); }
    double ratio() const { return k / 4.0; }
    long long wide() const { return 1LL << (32 + k); }
    char letter() const { return static_cast<char>('a' + k); }
    bool operator!() const { return k == 0; }
    const Dir *self() const { return this; }
    enum Kind { A, B = 5 };
    Kind kind() const { return k ? B : A; }
};
union Un { int i; int get() const { return i; } };
struct Entry { Dir dir; Un un; };

template <class E> struct Flow {
    long long depth = 0;
    double sum = 0;
    template <class Fn> void strs(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.label().size() * f(k) + s[k].dir.copy().size();
    }
    template <class Fn> void scal(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) {
            sum += s[k].dir.ratio() * f(k);
            depth += s[k].dir.wide() + s[k].dir.letter() + s[k].dir.text()[0] + s[k].dir.kind() + s[k].dir.self()->k;
        }
    }
    template <class Fn> void uni(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].un.get() * f(k);
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) { opt::Entry e; e.dir.k = k; e.dir.name = std::string(k + 1, 'x'); e.un.i = k * 11; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.strs(v, weight); std::printf("%lld\n", f.depth);
    f.scal(v, weight); std::printf("%lld %.3f\n", f.depth, f.sum);
    f.uni(v, weight); std::printf("%lld\n", f.depth);
    return 0;
}
