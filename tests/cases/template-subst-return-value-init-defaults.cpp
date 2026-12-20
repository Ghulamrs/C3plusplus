// `return V();` under a binding where V's constructor takes a default that is itself a class temporary completed from
// its own constructor's default ([dcl.fct.default]/9): the made body carries both groups of defaults.
#include <cstdio>

struct Counted {
    int id;
    Counted(int x = 4) : id(x) {}
};

struct Chain {
    int v;
    Chain(Counted c = Counted()) : v(c.id * 10) {}
};

template <class V> struct Table {
    V fresh() { return V(); }
    int twice() { return V().v + fresh().v; }
};

int main() {
    Table<Chain> t;
    std::printf("%d %d\n", t.fresh().v, t.twice());
    return 0;
}
