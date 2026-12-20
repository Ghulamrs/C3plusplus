#include <cstdio>
#include <string>

struct Pair {
    int a;
    int b;
};

template <class F, class R, class... Args> struct Model {
    static R call(void *p, Args... a) { return (*static_cast<F *>(p))(a...); }
};

struct MakePair {
    int base;
    Pair operator()(int x) const { return Pair{base + x, base * x}; }
};

struct Spell {
    char c;
    std::string operator()(int n) const { return std::string(static_cast<std::size_t>(n), c); }
    std::string operator()() const { return std::string(2, c); }
};

int main() {
    MakePair m{3};
    Spell s{'z'};
    const Pair p = Model<MakePair, Pair, int>::call(&m, 4);
    const std::string w = Model<Spell, std::string, int>::call(&s, 5);
    const std::string v = Model<Spell, std::string>::call(&s);
    std::printf("%d %d %s %s\n", p.a, p.b, w.c_str(), v.c_str());
}
