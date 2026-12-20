#include <cstdio>
struct Greedy {
    int v;
    Greedy(int x) : v(x) {}
    template <class T> Greedy(T &&t) : v(t.v + 1000) {}
    Greedy(const Greedy &o) : v(o.v + 10) {}
};
int take(Greedy t) { return t.v; }
template <class T> int ttake(T t) { return t.v; }
int main() {
    Greedy g(6);
    Greedy h = g;
    std::printf("%d %d %d\n", h.v, take(g), ttake(g));
    return 0;
}
