// A class local in a body made from the read, of a class whose constructor or destructor the compiler writes:
// the read's choice is marked used as the replay's constructLocal marks it, or the unit never defines it.
#include <cstdio>
#include <string>
#include <vector>

namespace opt {
struct Edge { int from = 0; int to = -1; };
struct Named { std::string s; int n = 3; };
struct Moved { std::string s; int n = 4; };
struct Braced { std::string s; int n = 5; };
struct Kept { std::string s; int n = 6; };
inline int take(Kept k) { return k.n; }
template <class T> struct Graph {
    std::vector<Edge> es;
    void connect(int f, int t) { Edge e; e.from = f; e.to = t; es.push_back(e); }
    int named() { Named n; n.s = "ab"; return static_cast<int>(n.s.size()) + n.n; }
    int moved() { Moved m = Moved(); return m.n; }
    int braced() { Braced b{}; return b.n; }
    int passed() { Kept k; return take(k); }
    int arrays() { Edge a[2]; return a[0].to + a[1].to; }
};
}

int main() {
    opt::Graph<int> g;
    g.connect(1, 2);
    std::printf("%d %d %d %d %d %d\n", static_cast<int>(g.es.size()), g.named(), g.moved(), g.braced(), g.passed(), g.arrays());
    return 0;
}
