#include <cstdio>
#include <vector>
#include <algorithm>
#include <functional>
static int copy, dtor;
struct K { int v; K(int x) : v(x) {} K(const K &o) : v(o.v) { copy++; } ~K() { dtor++; } };
template <class E> struct Flow {
    std::vector<E> v;
    int sorted() {
        int cmp = 0;
        std::sort(v.begin(), v.end(), [&](const E &x, const E &y) { cmp++; return y < x; });
        return (int)v[0] * 10 + (cmp > 0);
    }
    int held(int p) {
        K k(p);
        std::function<int(int)> f = [&k, this](int x) { return k.v + x + (int)v.size(); };
        return f(1) + f(2);
    }
    int counted(int p) {
        K k(p);
        auto g = [k](int x) { return k.v * x; };
        auto h = g;
        return g(2) + h(3);
    }
};
int main() {
    Flow<int> f; f.v.push_back(3); f.v.push_back(9); f.v.push_back(5);
    Flow<short> g; g.v.push_back(4); g.v.push_back(1);
    int a = f.sorted(), b = g.sorted(), c = f.held(10), d = g.counted(5);
    std::printf("%d %d %d %d live %d\n", a, b, c, d, copy - dtor + 0);
    return 0;
}
