#include <cstdio>
int copies = 0, dtors = 0;
struct Tr { int v; Tr(int x = 0) : v(x) {} Tr(const Tr &o) : v(o.v) { ++copies; } ~Tr() { ++dtors; } };
struct Base {
    template <class T> static int take(Tr t, T extra) { return t.v + static_cast<int>(extra); }
    static int plain(Tr t, int extra) { return t.v + extra; }
};
int main() {
    int a = Base::plain(Tr(3), 1);
    std::printf("%d copies=%d dtors=%d\n", a, copies, dtors);
    int b = Base::take(Tr(3), 1);
    std::printf("%d copies=%d dtors=%d\n", b, copies, dtors);
    return 0;
}
